#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <algorithm>
#include <cstring>
#include <iostream>
#include <nlohmann/json.hpp>
#include <vector>

#include "../trinoAPIWrapper/columnDescription.hpp"
#include "../trinoAPIWrapper/trinoExceptions.hpp"
#include "../util/rowToBuffer.hpp"
#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

using json = nlohmann::json;

/*
Character data may be read in pieces: when the buffer is too small, the
application calls SQLGetData again for the same column and must get the
next part, until SQL_NO_DATA. Returning the start of the value every time
would make such an application loop forever.
*/
static SQLRETURN getCharDataInPieces(Statement* statement,
                                     SQLUSMALLINT columnNumber,
                                     const json& value,
                                     SQLPOINTER buffer,
                                     SQLLEN bufferLength,
                                     SQLLEN* strLen_or_IndPtr) {
  std::string text = jsonValueToAnsiText(value);

  if (statement->getDataColumn != columnNumber) {
    statement->getDataColumn = columnNumber;
    statement->getDataOffset = 0;
  } else if (statement->getDataOffset >= text.size() and
             statement->getDataOffset > 0) {
    // Everything has already been returned.
    return SQL_NO_DATA;
  }

  size_t offset     = statement->getDataOffset;
  size_t remaining  = text.size() - offset;
  size_t copyLength = 0;
  if (buffer and bufferLength > 0) {
    copyLength =
        std::min<size_t>(remaining, static_cast<size_t>(bufferLength - 1));
    memcpy(buffer, text.data() + offset, copyLength);
    static_cast<char*>(buffer)[copyLength] = '\0';
  }
  if (strLen_or_IndPtr) {
    *strLen_or_IndPtr = static_cast<SQLLEN>(remaining);
  }
  statement->getDataOffset = offset + copyLength;
  if (text.empty()) {
    // Mark an empty value as fully read, so a second call gets SQL_NO_DATA.
    statement->getDataOffset = 1;
  }

  if (copyLength < remaining) {
    statement->setError(ErrorInfo("String data, right truncated", "01004"));
    return SQL_SUCCESS_WITH_INFO;
  }
  return SQL_SUCCESS;
}

static SQLRETURN getDataImpl(Statement* statement,
                             SQLUSMALLINT columnNumber,
                             SQLSMALLINT cDataType,
                             SQLPOINTER buffer,
                             SQLLEN bufferLength,
                             SQLLEN* strLen_or_IndPtr) {
  const std::vector<ColumnDescription>& columnDescriptions =
      statement->trinoQuery->getColumnDescriptions();

  // Make sure the column number is within the bounds of the columns
  // returned by the query.
  if (columnNumber < 1 || columnNumber > columnDescriptions.size()) {
    WriteLog(LL_ERROR, "  ERROR: SQLGetData - Column out of bounds");
    statement->setError(ErrorInfo("Invalid descriptor index", "07009"));
    return SQL_ERROR;
  }
  if (statement->getFetchedPosition() < 0) {
    statement->setError(ErrorInfo("Invalid cursor state", "24000"));
    return SQL_ERROR;
  }

  Descriptor* rowDescriptor = statement->getRowDescriptor();
  // The bookmark column is column 0
  DescriptorField descriptorField = rowDescriptor->getField(columnNumber);
  SQLSMALLINT odbcDataType        = descriptorField.odbcDataType;

  SQLLEN fetchedPosition = statement->getFetchedPosition();
  const json& rowData = statement->trinoQuery->getRowAtIndex(fetchedPosition);
  const json& value   = rowData[columnNumber - 1];

  // Handle null data
  if (value.is_null()) {
    if (statement->getDataColumn == columnNumber) {
      return SQL_NO_DATA;
    }
    statement->getDataColumn = columnNumber;
    statement->getDataOffset = 1;
    if (strLen_or_IndPtr) {
      *strLen_or_IndPtr = SQL_NULL_DATA;
    }
    WriteLog(LL_TRACE, "  Returning NULL for requested data");
    return SQL_SUCCESS;
  }

  if (cDataType == SQL_C_DEFAULT) {
    // Character data is the one conversion every column supports.
    cDataType = SQL_C_CHAR;
  }
  if (cDataType == SQL_C_CHAR) {
    return getCharDataInPieces(
        statement, columnNumber, value, buffer, bufferLength, strLen_or_IndPtr);
  }

  // Fixed-length types are returned whole, once.
  if (statement->getDataColumn == columnNumber) {
    return SQL_NO_DATA;
  }
  statement->getDataColumn = columnNumber;
  statement->getDataOffset = 1;

  ColumnToBufferStatus status = columnToBuffer(cDataType,
                                               odbcDataType,
                                               rowData,
                                               columnNumber,
                                               buffer,
                                               bufferLength,
                                               strLen_or_IndPtr,
                                               descriptorField.precision,
                                               descriptorField.scale);
  if (!status.isSuccess) {
    statement->setError(ErrorInfo(
        "Restricted data type attribute violation: cannot convert column " +
            std::to_string(columnNumber) + " to C type " +
            std::to_string(cDataType),
        "07006"));
    return SQL_ERROR;
  }
  return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLGetData(SQLHSTMT StatementHandle,
                             SQLUSMALLINT columnNumber,
                             SQLSMALLINT cDataType,
                             _Out_writes_opt_(_Inexpressible_(bufferLength))
                                 SQLPOINTER buffer,
                             SQLLEN bufferLength,
                             _Out_opt_ SQLLEN* strLen_or_IndPtr) {
  WriteLog(LL_TRACE, "Entering SQLGetData");
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  try {
    return getDataImpl(statement,
                       columnNumber,
                       cDataType,
                       buffer,
                       bufferLength,
                       strLen_or_IndPtr);
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR, "  ERROR in SQLGetData: " + std::string(ex.what()));
    statement->setError(ErrorInfo(std::string("SQLGetData: ") + ex.what(),
                                  sqlStateForException(ex)));
    return SQL_ERROR;
  }
}
