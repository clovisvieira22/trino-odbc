#include "../util/windowsLean.hpp"
#include <sql.h>
#include <string.h>

#include "../trinoAPIWrapper/trinoExceptions.hpp"
#include "../trinoAPIWrapper/trinoQuery.hpp"
#include "../util/stringFromChar.hpp"
#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

SQLRETURN SQL_API SQLExecDirect(SQLHSTMT StatementHandle,
                                _In_reads_opt_(TextLength)
                                    SQLCHAR* StatementText,
                                SQLINTEGER TextLength) {
  WriteLog(LL_TRACE, "Entering SQLExecDirect");

  if (not StatementText) {
    WriteLog(LL_ERROR, " ERROR: No StatementText defined for query");
    return SQL_ERROR;
  }

  Statement* statementPtr = reinterpret_cast<Statement*>(StatementHandle);

  try {
    Statement* statement  = (Statement*)StatementHandle;
    std::string queryText = stringFromChar(StatementText, TextLength);
    WriteLog(LL_DEBUG, "  Query: " + queryText);
    // SQLExecDirect replaces any statement prepared earlier on this handle.
    statement->hasPreparedText = false;
    statement->executedEarly   = false;
    TrinoQuery* trinoQuery     = statement->trinoQuery;
    trinoQuery->setQuery(queryText);
    trinoQuery->post();
    statement->executed = true;
    // Report a failing query (syntax error, missing table, no permission)
    // here, as applications expect, instead of as an empty result.
    return waitForResultColumns(statement, SQL_SUCCESS);
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR,
             "  ERROR: Exception thrown during SQLExecDirect: " +
                 std::string(ex.what()));
    statementPtr->setError(ErrorInfo("SQLExecDirect: " + std::string(ex.what()),
                                     sqlStateForException(ex)));
    return SQL_ERROR;
  }
}
