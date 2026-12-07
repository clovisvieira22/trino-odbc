#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/writeLog.hpp"
#include "constants/statementAttrs.hpp"
#include "handles/statementHandle.hpp"

SQLRETURN SQL_API SQLGetStmtAttr(SQLHSTMT StatementHandle,
                                 SQLINTEGER Attribute,
                                 _Out_writes_opt_(_Inexpressible_(BufferLength))
                                     SQLPOINTER Value,
                                 SQLINTEGER BufferLength,
                                 _Out_opt_ SQLINTEGER* StringLength) {
  WriteLog(LL_TRACE, "Entering SQLGetStmtAttr");
  if (!StatementHandle) {
    WriteLog(LL_ERROR, "  ERROR: Invalid statement handle");
    if (Value) {
      Value = nullptr;
    }
    if (StringLength) {
      StringLength = 0;
    }
    return SQL_INVALID_HANDLE;
  }

  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);

  Descriptor* ard = statement->getRowDescriptor();
  Descriptor* ird = statement->impRowDesc;
  auto setULen    = [&](SQLULEN value) {
    if (Value) {
      *reinterpret_cast<SQLULEN*>(Value) = value;
    }
    if (StringLength) {
      *StringLength = sizeof(SQLULEN);
    }
  };
  auto setPtr = [&](SQLPOINTER value) {
    if (Value) {
      *reinterpret_cast<SQLPOINTER*>(Value) = value;
    }
    if (StringLength) {
      *StringLength = sizeof(SQLPOINTER);
    }
  };

  switch (Attribute) {
    case SQL_ATTR_ROW_ARRAY_SIZE: // 27
    case SQL_ROWSET_SIZE:         // 9
      setULen(ard->Field_ArraySize);
      break;
    case SQL_ATTR_ROW_BIND_TYPE: // 5
      setULen(ard->Field_BindType);
      break;
    case SQL_ATTR_ROW_BIND_OFFSET_PTR: // 23
      setPtr(ard->Field_BindOffsetPtr);
      break;
    case SQL_ATTR_ROW_STATUS_PTR: // 25
      setPtr(ird->Field_ArrayStatusPtr);
      break;
    case SQL_ATTR_ROWS_FETCHED_PTR: // 26
      setPtr(ird->Field_RowsProcessedPtr);
      break;
    case SQL_ATTR_MAX_ROWS: // 1
      setULen(statement->maxRows);
      break;
    case SQL_ATTR_QUERY_TIMEOUT: // 0
      setULen(statement->queryTimeout);
      break;
    case SQL_ATTR_CURSOR_TYPE: // 6
      setULen(SQL_CURSOR_FORWARD_ONLY);
      break;
    case SQL_ATTR_CONCURRENCY: // 7
      setULen(SQL_CONCUR_READ_ONLY);
      break;
    case SQL_ATTR_CURSOR_SCROLLABLE: // -1
      setULen(SQL_NONSCROLLABLE);
      break;
    case SQL_ATTR_CURSOR_SENSITIVITY: // -2
      setULen(SQL_INSENSITIVE);
      break;
    case SQL_ATTR_ASYNC_ENABLE: // 4
      setULen(SQL_ASYNC_ENABLE_OFF);
      break;
    case SQL_ATTR_USE_BOOKMARKS: // 12
      setULen(SQL_UB_OFF);
      break;
    case SQL_ATTR_RETRIEVE_DATA: // 11
      setULen(SQL_RD_ON);
      break;
    case SQL_ATTR_NOSCAN: // 2
      setULen(SQL_NOSCAN_OFF);
      break;
    case SQL_ATTR_MAX_LENGTH: // 3
      setULen(0);
      break;
    case SQL_ATTR_METADATA_ID:     // 10014
    case SQL_ATTR_ENABLE_AUTO_IPD: // 15
      setULen(SQL_FALSE);
      break;
    case SQL_ATTR_PARAMSET_SIZE: // 22
      setULen(1);
      break;
    case SQL_ATTR_ROW_NUMBER: { // 14
      if (Value) {
        // Row numbers are 1-based; the position is 0-based (-1 = none).
        *reinterpret_cast<SQLULEN*>(Value) =
            static_cast<SQLULEN>(statement->getFetchedPosition() + 1);
      }
      if (StringLength) {
        *StringLength = sizeof(SQLULEN*);
      }
      break;
    }
    case SQL_ATTR_APP_ROW_DESC: { // 10010
      if (Value) {
        *reinterpret_cast<SQLPOINTER*>(Value) = statement->appRowDesc;
      }
      if (StringLength) {
        *StringLength = sizeof(SQLPOINTER*);
      }
      break;
    }
    case SQL_ATTR_APP_PARAM_DESC: { // 10011
      if (Value) {
        *reinterpret_cast<SQLPOINTER*>(Value) = statement->appParamDesc;
      }
      if (StringLength) {
        *StringLength = sizeof(SQLPOINTER*);
      }
      break;
    }
    case SQL_ATTR_IMP_ROW_DESC: { // 10012
      if (Value) {
        *reinterpret_cast<SQLPOINTER*>(Value) = statement->impRowDesc;
      }
      if (StringLength) {
        *StringLength = sizeof(SQLPOINTER*);
      }
      break;
    }
    case SQL_ATTR_IMP_PARAM_DESC: { // 10013
      if (Value) {
        *reinterpret_cast<SQLPOINTER*>(Value) = statement->impParamDesc;
      }
      if (StringLength) {
        *StringLength = sizeof(SQLPOINTER*);
      }
      break;
    }
    case SQL_ATTR_RAW_STATEMENT_HANDLE: { // 1001
      // Driver defined - get raw statement handle, no ODBC proxy.
      if (Value) {
        *reinterpret_cast<SQLPOINTER*>(Value) = StatementHandle;
      }
      if (StringLength) {
        *StringLength = sizeof(SQLPOINTER*);
      }
      break;
    }
    default: {
      WriteLog(LL_ERROR,
               "  ERROR: Unsupported attribute: " + std::to_string(Attribute));
      if (Value) {
        memset(Value, 0, BufferLength);
      }
      if (StringLength) {
        *StringLength = 0;
      }
      ErrorInfo errorInfo("Unknown Statement Attribute", "HY092");
      statement->setError(errorInfo);
      return SQL_ERROR;
    }
  }
  WriteLog(LL_TRACE,
           "  Finished getting attribute: " + std::to_string(Attribute));
  return SQL_SUCCESS;
}
