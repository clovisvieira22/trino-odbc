#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

/*
The cursor is forward-only, so the only orientation is SQL_FETCH_NEXT,
which is exactly SQLFetch (including block fetches with
SQL_ATTR_ROW_ARRAY_SIZE).
*/
SQLRETURN SQL_API SQLFetchScroll(SQLHSTMT StatementHandle,
                                 SQLSMALLINT FetchOrientation,
                                 SQLLEN FetchOffset) {
  WriteLog(LL_TRACE, "Entering SQLFetchScroll");
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  if (FetchOrientation != SQL_FETCH_NEXT) {
    Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
    statement->setError(
        ErrorInfo("Fetch type out of range (cursor is forward-only)", "HY106"));
    return SQL_ERROR;
  }
  return SQLFetch(StatementHandle);
}
