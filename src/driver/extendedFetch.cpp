#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

/*
ODBC 2 block fetch. Only SQL_FETCH_NEXT is possible on a forward-only
cursor. The row count and row status go to the arguments instead of the
statement attributes, so they are swapped in for the duration of the call.
*/
SQLRETURN SQL_API SQLExtendedFetch(SQLHSTMT hstmt,
                                   SQLUSMALLINT fFetchType,
                                   SQLLEN irow,
                                   _Out_opt_ SQLULEN* pcrow,
                                   _Out_opt_ SQLUSMALLINT* rgfRowStatus) {
  WriteLog(LL_TRACE, "Entering SQLExtendedFetch");
  if (!hstmt) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(hstmt);
  if (fFetchType != SQL_FETCH_NEXT) {
    statement->setError(
        ErrorInfo("Fetch type out of range (cursor is forward-only)", "HY106"));
    return SQL_ERROR;
  }
  Descriptor* ird               = statement->impRowDesc;
  SQLULEN* savedRowsFetched     = ird->Field_RowsProcessedPtr;
  SQLUSMALLINT* savedRowStatus  = ird->Field_ArrayStatusPtr;
  ird->Field_RowsProcessedPtr   = pcrow;
  ird->Field_ArrayStatusPtr     = rgfRowStatus;
  SQLRETURN ret                 = SQLFetch(hstmt);
  ird->Field_RowsProcessedPtr   = savedRowsFetched;
  ird->Field_ArrayStatusPtr     = savedRowStatus;
  return ret;
}
