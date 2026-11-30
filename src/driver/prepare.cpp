#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/randomStr.hpp"
#include "../util/stringFromChar.hpp"
#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

SQLRETURN SQL_API SQLPrepare(SQLHSTMT StatementHandle,
                             _In_reads_(TextLength) SQLCHAR* StatementText,
                             SQLINTEGER TextLength) {
  WriteLog(LL_DEBUG, "Entering SQLPrepare");

  if (not StatementText) {
    WriteLog(LL_ERROR, " ERROR: No StatementText defined for query");
    return SQL_ERROR;
  }

  Statement* statementPtr = reinterpret_cast<Statement*>(StatementHandle);


  try {
    /*
    The statement is not sent to Trino here. SQLExecute sends it, or the
    first metadata call (SQLNumResultCols, SQLDescribeCol, SQLColAttribute)
    when the application asks for the result columns before executing, as
    Tableau does. A server-side PREPARE is only used when the application
    binds parameters. This avoids the per-connection prepared statement
    header growing with every query an application such as Tableau runs.
    */
    // Clear out any previously bound parameters. Since this is a new
    // prepared statement, bound parameters from a prior prepared statement
    // must not interfere.
    statementPtr->impParamDesc->reset();
    statementPtr->preparedText      = stringFromChar(StatementText, TextLength);
    statementPtr->hasPreparedText   = true;
    statementPtr->executedEarly     = false;
    statementPtr->executed          = false;
    statementPtr->setError(ErrorInfo());
    WriteLog(LL_DEBUG, "  Prepared Query: " + statementPtr->preparedText);
    return SQL_SUCCESS;

  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR,
             "  ERROR: Exception thrown during SQLPrepare: " +
                 std::string(ex.what()));
    // Set the diagnostic record on the statement handle
    // to make it possible to tell what happened here.
    ErrorInfo errorInfo("Exception thrown during SQLPrepare: " +
                            std::string(ex.what()),
                        "HY000");
    statementPtr->setError(errorInfo);
    return SQL_ERROR;
  }
  // We should never get here, but let's have this in place just in case.
  return SQL_ERROR;
}
