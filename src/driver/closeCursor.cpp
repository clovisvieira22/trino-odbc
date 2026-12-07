#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

SQLRETURN SQL_API SQLCloseCursor(SQLHSTMT StatementHandle) {
  WriteLog(LL_TRACE, "Entering SQLCloseCursor");
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  // Same as SQLFreeStmt(SQL_CLOSE): stop the query, keep the bindings.
  statement->reset();
  return SQL_SUCCESS;
}
