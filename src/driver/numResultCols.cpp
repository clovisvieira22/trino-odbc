#include "../util/windowsLean.hpp"
#include <sql.h>

#include "../trinoAPIWrapper/trinoExceptions.hpp"
#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

SQLRETURN SQL_API SQLNumResultCols(SQLHSTMT StatementHandle,
                                   _Out_ SQLSMALLINT* ColumnCount) {
  WriteLog(LL_TRACE, "Entering SQLNumResultCols");
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  try {
    ensurePreparedQueryStarted(statement);
    SQLSMALLINT queryColumnCount = statement->trinoQuery->getColumnCount();
    if (ColumnCount) {
      *ColumnCount = queryColumnCount;
    }
    WriteLog(LL_TRACE,
             "  Result col count is set to: " +
                 std::to_string(queryColumnCount));
    return statement->trinoQuery->hasError() ? SQL_ERROR : SQL_SUCCESS;
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR,
             "  ERROR in SQLNumResultCols: " + std::string(ex.what()));
    statement->setError(ErrorInfo(std::string("SQLNumResultCols: ") + ex.what(),
                                  sqlStateForException(ex)));
    return SQL_ERROR;
  }
}
