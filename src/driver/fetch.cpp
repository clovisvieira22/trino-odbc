#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <algorithm>
#include <cstdint>
#include <string>

#include "../trinoAPIWrapper/trinoExceptions.hpp"
#include "../trinoAPIWrapper/trinoQuery.hpp"
#include "../util/rowToBuffer.hpp"
#include "../util/writeLog.hpp"
#include "handles/descriptorHandle.hpp"
#include "handles/statementHandle.hpp"

// Size in bytes of one element of a bound column array.
static SQLULEN fixedCTypeSize(SQLSMALLINT cType, SQLLEN bufferLength) {
  switch (cType) {
    case SQL_C_BIT:
    case SQL_C_TINYINT:
    case SQL_C_STINYINT:
    case SQL_C_UTINYINT:
      return 1;
    case SQL_C_SHORT:
    case SQL_C_SSHORT:
    case SQL_C_USHORT:
      return 2;
    case SQL_C_LONG:
    case SQL_C_SLONG:
    case SQL_C_ULONG:
    case SQL_C_FLOAT:
      return 4;
    case SQL_C_SBIGINT:
    case SQL_C_UBIGINT:
    case SQL_C_DOUBLE:
      return 8;
    case SQL_C_DATE:
    case SQL_C_TYPE_DATE:
      return sizeof(SQL_DATE_STRUCT);
    case SQL_C_TIME:
    case SQL_C_TYPE_TIME:
      return sizeof(SQL_TIME_STRUCT);
    case SQL_C_TIMESTAMP:
    case SQL_C_TYPE_TIMESTAMP:
      return sizeof(SQL_TIMESTAMP_STRUCT);
    case SQL_C_NUMERIC:
      return sizeof(SQL_NUMERIC_STRUCT);
    case SQL_C_GUID:
      return sizeof(SQLGUID);
    default:
      return static_cast<SQLULEN>(std::max<SQLLEN>(bufferLength, 0));
  }
}

/*
Compute where row `rowInBlock` of a bound column lives, following the ODBC
rules for column-wise and row-wise binding and the optional bind offset.
*/
static void locateBoundBuffers(Descriptor* rowDescriptor,
                               const DescriptorField& field,
                               SQLULEN rowInBlock,
                               void** buffer,
                               SQLLEN** strLenOrInd) {
  SQLLEN bindOffset = 0;
  if (rowDescriptor->Field_BindOffsetPtr) {
    bindOffset = *rowDescriptor->Field_BindOffsetPtr;
  }
  SQLULEN bindType = rowDescriptor->Field_BindType;

  char* data = static_cast<char*>(field.bufferPtr);
  char* ind  = reinterpret_cast<char*>(field.bufferStrLenOrIndPtr);

  if (bindType == SQL_BIND_BY_COLUMN) {
    // Column-wise: each column has its own array of values. For fixed-size
    // C types the element size is the size of the type (BufferLength may be
    // 0); for character data it is BufferLength.
    if (data) {
      data += bindOffset +
              rowInBlock * fixedCTypeSize(field.bufferCDataType,
                                          field.bufferLength);
    }
    if (ind) {
      ind += bindOffset + rowInBlock * sizeof(SQLLEN);
    }
  } else {
    // Row-wise: the application has an array of structs, bindType bytes
    // apart.
    if (data) {
      data += bindOffset + rowInBlock * bindType;
    }
    if (ind) {
      ind += bindOffset + rowInBlock * bindType;
    }
  }
  *buffer      = data;
  *strLenOrInd = reinterpret_cast<SQLLEN*>(ind);
}

static void handleBoundColumns(Statement* statement, SQLULEN rowInBlock) {
  /*
  Every time we fetch a row, we need to check if any of the data
  that was returned is from a column that has been bound to a
  buffer. If it has, we need to copy the data directly into
  the buffer before returning from the call to SQLFetch().
  */

  // First, make sure we have column information. We can't do anything with
  // bound columns until we know what columns we have.
  if (not statement->trinoQuery->hasColumnData()) {
    statement->trinoQuery->poll(UntilColumnsLoaded);
  }

  int16_t columnCount       = statement->trinoQuery->getColumnCount();
  Descriptor* rowDescriptor = statement->getRowDescriptor();
  SQLLEN fetchedPosition    = statement->getFetchedPosition();
  const json& rowData = statement->trinoQuery->getRowAtIndex(fetchedPosition);

  // Field indices start at 1 because index 0 is the "bookmark" column.
  for (auto i = 1; i <= columnCount; i++) {
    const DescriptorField& field = rowDescriptor->getFieldRef(i);

    // If the column isn't bound, there's nothing to be done.
    if (field.bufferPtr == nullptr and field.bufferStrLenOrIndPtr == nullptr) {
      continue;
    }

    void* buffer;
    SQLLEN* strLen_or_IndPtr;
    locateBoundBuffers(
        rowDescriptor, field, rowInBlock, &buffer, &strLen_or_IndPtr);

    // NULL values only set the indicator. Without this, the buffer would
    // keep the previous row's value and the indicator its previous length.
    if (rowData[i - 1].is_null()) {
      if (strLen_or_IndPtr) {
        *strLen_or_IndPtr = SQL_NULL_DATA;
      }
      continue;
    }
    if (buffer == nullptr) {
      continue;
    }

    SQLLEN bufferLength      = field.bufferLength;
    SQLSMALLINT cDataType    = field.bufferCDataType;
    SQLSMALLINT odbcDataType = field.odbcDataType;
    SQLULEN columnNumber     = i;

    // This is in a tight loop, so best to not even execute it
    // if there's a chance of skipping the calls to std::to_string.
    if (getLogLevel() <= LL_TRACE) {
      WriteLog(LL_TRACE, "  Bound column detected. Writing value");
      WriteLog(LL_TRACE, "  ODBC Type is: " + std::to_string(odbcDataType));
      WriteLog(LL_TRACE, "  C Type is: " + std::to_string(cDataType));
    }

    columnToBuffer(cDataType,
                   odbcDataType,
                   rowData,
                   columnNumber,
                   buffer,
                   bufferLength,
                   strLen_or_IndPtr,
                   field.precision,
                   field.scale);
  }
}

/*
Advance the cursor by exactly one row, polling Trino for more data when the
rows we hold are used up. Returns SQL_SUCCESS (positioned on a new row),
SQL_NO_DATA (no rows remain) or SQL_ERROR.
*/
static SQLRETURN advanceOneRow(Statement* statement) {
  TrinoQuery* trinoQuery = statement->trinoQuery;

  while (true) {
    bool trinoQueryCompleted   = trinoQuery->getIsCompleted();
    int64_t trinoQueryRowCount = trinoQuery->getCurrentRowCount();
    SQLLEN fetchedPosition     = statement->getFetchedPosition();

    if (fetchedPosition < (trinoQueryRowCount - 1)) {
      // Data is waiting to be read.
      statement->setFetchedPosition(fetchedPosition + 1);
      return SQL_SUCCESS;
    }
    if (trinoQueryCompleted) {
      // The query is done and every row has been read.
      WriteLog(LL_TRACE, "  SQLFetch is indicating that no data remains");
      trinoQuery->checkpointRowPosition(fetchedPosition);
      return SQL_NO_DATA;
    }
    // The query is not completed yet. Free memory used by rows already
    // read, then ask Trino for more.
    trinoQuery->checkpointRowPosition(fetchedPosition);
    WriteLog(LL_TRACE, "  Trino query not completed. Polling until new data");
    trinoQuery->poll(statement->fetchPollMode);
    if (trinoQuery->hasError()) {
      return SQL_ERROR;
    }
  }
}

static SQLRETURN fetchImpl(Statement* statement) {
  Descriptor* rowDescriptor = statement->getRowDescriptor();
  Descriptor* impRowDesc    = statement->impRowDesc;
  SQLULEN arraySize         = rowDescriptor->Field_ArraySize;
  if (arraySize == 0) {
    arraySize = 1;
  }

  // Before anything else, a query that failed must be reported as an
  // error, not as an empty result.
  if (statement->trinoQuery->hasError()) {
    return SQL_ERROR;
  }

  SQLULEN rowsFetched = 0;
  SQLRETURN lastResult = SQL_SUCCESS;
  for (SQLULEN k = 0; k < arraySize; k++) {
    if (statement->maxRows > 0 and
        statement->rowsReturned >= statement->maxRows) {
      lastResult = SQL_NO_DATA;
      break;
    }
    lastResult = advanceOneRow(statement);
    if (lastResult != SQL_SUCCESS) {
      break;
    }
    statement->rowsReturned++;
    handleBoundColumns(statement, k);
    if (impRowDesc->Field_ArrayStatusPtr) {
      impRowDesc->Field_ArrayStatusPtr[k] = SQL_ROW_SUCCESS;
    }
    rowsFetched++;
  }

  if (impRowDesc->Field_ArrayStatusPtr) {
    for (SQLULEN k = rowsFetched; k < arraySize; k++) {
      impRowDesc->Field_ArrayStatusPtr[k] = SQL_ROW_NOROW;
    }
  }
  if (impRowDesc->Field_RowsProcessedPtr) {
    *impRowDesc->Field_RowsProcessedPtr = rowsFetched;
  }

  if (lastResult == SQL_ERROR) {
    return SQL_ERROR;
  }
  return rowsFetched > 0 ? SQL_SUCCESS : SQL_NO_DATA;
}

SQLRETURN SQL_API SQLFetch(SQLHSTMT StatementHandle) {
  WriteLog(LL_TRACE, "Entering SQLFetch");
  if (!StatementHandle) {
    WriteLog(LL_ERROR, "  ERROR: Invalid statement handle");
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  try {
    return fetchImpl(statement);
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR,
             "  ERROR: Exception thrown during SQLFetch: " +
                 std::string(ex.what()));
    statement->setError(ErrorInfo(std::string("SQLFetch: ") + ex.what(),
                                  sqlStateForException(ex)));
    return SQL_ERROR;
  }
}
