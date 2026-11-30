#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

// Count the '?' parameter markers in a statement, skipping string
// literals, quoted identifiers and comments.
static SQLSMALLINT countParameterMarkers(const std::string& sql) {
  SQLSMALLINT count = 0;
  size_t i          = 0;
  while (i < sql.size()) {
    char c = sql[i];
    if (c == '\'' or c == '"') {
      char quote = c;
      i++;
      while (i < sql.size()) {
        if (sql[i] == quote) {
          if (i + 1 < sql.size() and sql[i + 1] == quote) {
            i += 2;
            continue;
          }
          break;
        }
        i++;
      }
    } else if (c == '-' and i + 1 < sql.size() and sql[i + 1] == '-') {
      while (i < sql.size() and sql[i] != '\n') {
        i++;
      }
    } else if (c == '/' and i + 1 < sql.size() and sql[i + 1] == '*') {
      i += 2;
      while (i + 1 < sql.size() and not(sql[i] == '*' and sql[i + 1] == '/')) {
        i++;
      }
      i++;
    } else if (c == '?') {
      count++;
    }
    i++;
  }
  return count;
}

SQLRETURN SQL_API SQLNumParams(SQLHSTMT hstmt, _Out_opt_ SQLSMALLINT* pcpar) {
  WriteLog(LL_TRACE, "Entering SQLNumParams");
  if (!hstmt) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(hstmt);
  if (pcpar) {
    *pcpar = statement->hasPreparedText
                 ? countParameterMarkers(statement->preparedText)
                 : 0;
  }
  return SQL_SUCCESS;
}
