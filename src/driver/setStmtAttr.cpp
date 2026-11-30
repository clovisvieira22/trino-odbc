#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../trinoAPIWrapper/trinoQuery.hpp"
#include "../util/writeLog.hpp"
#include "constants/statementAttrs.hpp"
#include "handles/statementHandle.hpp"

SQLRETURN SQL_API SQLSetStmtAttr(SQLHSTMT StatementHandle,
                                 SQLINTEGER Attribute,
                                 _In_reads_(_Inexpressible_(StringLength))
                                     SQLPOINTER Value,
                                 SQLINTEGER StringLength) {
  WriteLog(LL_TRACE, "Entering SQLSetStmtAttr");
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);

  WriteLog(LL_TRACE, "  Setting attribute: " + std::to_string(Attribute));
  // Integer attributes are passed by value in the pointer itself.
  SQLULEN intValue = reinterpret_cast<SQLULEN>(Value);
  Descriptor* ard  = statement->getRowDescriptor();
  Descriptor* ird  = statement->impRowDesc;

  // When the application asks for something this forward-only, read-only
  // driver cannot do, ODBC says to substitute a similar value and return
  // SQLSTATE 01S02 (option value changed).
  auto optionChanged = [&]() {
    statement->setError(ErrorInfo("Option value changed", "01S02"));
    return SQL_SUCCESS_WITH_INFO;
  };

  switch (Attribute) {
    case SQL_ATTR_ROWS_FETCHED_PTR: { // 26
      ird->Field_RowsProcessedPtr = static_cast<SQLULEN*>(Value);
      break;
    }
    case SQL_ATTR_ROW_STATUS_PTR: { // 25
      ird->Field_ArrayStatusPtr = static_cast<SQLUSMALLINT*>(Value);
      break;
    }
    case SQL_ATTR_ROW_ARRAY_SIZE: // 27
    case SQL_ROWSET_SIZE: {       // 9 (ODBC 2)
      if (intValue == 0) {
        statement->setError(ErrorInfo("Invalid attribute value", "HY024"));
        return SQL_ERROR;
      }
      ard->Field_ArraySize = intValue;
      break;
    }
    case SQL_ATTR_ROW_BIND_TYPE: { // 5
      ard->Field_BindType = static_cast<SQLUINTEGER>(intValue);
      break;
    }
    case SQL_ATTR_ROW_BIND_OFFSET_PTR: { // 23
      ard->Field_BindOffsetPtr = static_cast<SQLLEN*>(Value);
      break;
    }
    case SQL_ATTR_MAX_ROWS: { // 1
      statement->maxRows = intValue;
      break;
    }
    case SQL_ATTR_QUERY_TIMEOUT: { // 0
      statement->queryTimeout = intValue;
      break;
    }
    case SQL_ATTR_CURSOR_TYPE: { // 6
      if (intValue != SQL_CURSOR_FORWARD_ONLY) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_CONCURRENCY: { // 7
      if (intValue != SQL_CONCUR_READ_ONLY) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_CURSOR_SCROLLABLE: { // -1
      if (intValue != SQL_NONSCROLLABLE) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_CURSOR_SENSITIVITY: { // -2
      if (intValue != SQL_UNSPECIFIED and intValue != SQL_INSENSITIVE) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_ASYNC_ENABLE: { // 4
      if (intValue != SQL_ASYNC_ENABLE_OFF) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_USE_BOOKMARKS: { // 12
      if (intValue != SQL_UB_OFF) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_RETRIEVE_DATA: { // 11
      if (intValue != SQL_RD_ON) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_NOSCAN:            // 2
    case SQL_ATTR_MAX_LENGTH:        // 3
    case SQL_ATTR_METADATA_ID:       // 10014
    case SQL_ATTR_ENABLE_AUTO_IPD: { // 15
      // Accepted and ignored.
      break;
    }
    case SQL_ATTR_PARAMSET_SIZE: { // 22
      if (intValue != 1) {
        return optionChanged();
      }
      break;
    }
    case SQL_ATTR_PARAM_BIND_TYPE:         // 18
    case SQL_ATTR_PARAMS_PROCESSED_PTR:    // 21
    case SQL_ATTR_PARAM_STATUS_PTR:        // 20
    case SQL_ATTR_PARAM_BIND_OFFSET_PTR: { // 17
      // Only single parameter sets are supported; these are ignored.
      break;
    }
    case SQL_ATTR_DEFAULT_FETCH_POLL_MODE: { // 1002
      SQLINTEGER pollModeInt = *reinterpret_cast<SQLINTEGER*>(Value);
      WriteLog(LL_TRACE,
               "  Attribute value is set to " + std::to_string(pollModeInt));
      statement->fetchPollMode = static_cast<TrinoQueryPollMode>(pollModeInt);
      break;
    }
    default: {
      WriteLog(LL_ERROR,
               "  ERROR: Attribute " + std::to_string(Attribute) +
                   " is not implemented");
      statement->setError(
          ErrorInfo("Optional feature not implemented", "HYC00"));
      return SQL_ERROR;
    }
  }

  return SQL_SUCCESS;
}
