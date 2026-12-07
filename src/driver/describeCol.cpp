#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../trinoAPIWrapper/trinoExceptions.hpp"
#include "../util/valuePtrHelper.hpp"
#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"
#include "mappings/typeMappings.hpp"

static SQLRETURN describeColImpl(Statement* statement,
                                 SQLUSMALLINT ColumnNumber,
                                 SQLCHAR* ColumnName,
                                 SQLSMALLINT BufferLength,
                                 SQLSMALLINT* NameLength,
                                 SQLSMALLINT* DataType,
                                 SQLULEN* ColumnSize,
                                 SQLSMALLINT* DecimalDigits,
                                 SQLSMALLINT* Nullable) {
  ensurePreparedQueryStarted(statement);
  const std::vector<ColumnDescription>& columnDescriptions =
      statement->trinoQuery->getColumnDescriptions();
  if (statement->trinoQuery->hasError()) {
    return SQL_ERROR;
  }
  if (ColumnNumber < 1 or ColumnNumber > columnDescriptions.size()) {
    statement->setError(ErrorInfo("Invalid descriptor index", "07009"));
    return SQL_ERROR;
  }

  const ColumnDescription& column = columnDescriptions.at(ColumnNumber - 1);
  OdbcTypeInfo typeInfo =
      describeTrinoType(column.getRawType(), column.getTypeArguments());

  bool truncated = writeNullTermStringToBuffer(
      ColumnName, column.getName(), BufferLength, NameLength);
  if (DataType) {
    *DataType = typeInfo.sqlType;
  }
  if (ColumnSize) {
    *ColumnSize = typeInfo.columnSize;
  }
  if (DecimalDigits) {
    *DecimalDigits = typeInfo.decimalDigits;
  }
  if (Nullable) {
    // Trino does not tell whether a result column can hold NULLs.
    *Nullable = SQL_NULLABLE;
  }
  if (truncated) {
    statement->setError(ErrorInfo("String data, right truncated", "01004"));
    return SQL_SUCCESS_WITH_INFO;
  }
  return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLDescribeCol(SQLHSTMT StatementHandle,
                                 SQLUSMALLINT ColumnNumber,
                                 _Out_writes_opt_(BufferLength)
                                     SQLCHAR* ColumnName,
                                 SQLSMALLINT BufferLength,
                                 _Out_opt_ SQLSMALLINT* NameLength,
                                 _Out_opt_ SQLSMALLINT* DataType,
                                 _Out_opt_ SQLULEN* ColumnSize,
                                 _Out_opt_ SQLSMALLINT* DecimalDigits,
                                 _Out_opt_ SQLSMALLINT* Nullable) {
  WriteLog(LL_TRACE, "Entering SQLDescribeCol");
  WriteLog(LL_TRACE, "  Column index: " + std::to_string(ColumnNumber));
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  try {
    return describeColImpl(statement,
                           ColumnNumber,
                           ColumnName,
                           BufferLength,
                           NameLength,
                           DataType,
                           ColumnSize,
                           DecimalDigits,
                           Nullable);
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR, "  ERROR in SQLDescribeCol: " + std::string(ex.what()));
    statement->setError(ErrorInfo(std::string("SQLDescribeCol: ") + ex.what(),
                                  sqlStateForException(ex)));
    return SQL_ERROR;
  }
}
