#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/writeLog.hpp"
#include "handles/connHandle.hpp"

SQLRETURN SQL_API SQLSetConnectOption(SQLHDBC ConnectionHandle,
                                      SQLUSMALLINT Option,
                                      SQLULEN Value) {
  // A deprecated ODBC2.0 version
  WriteLog(LL_WARN, "Entering SQLSetConnectOption (deprecated)");
  WriteLog(LL_WARN, "  Setting option: " + std::to_string(Option));
  WriteLog(LL_WARN, "  To value: " + std::to_string(Value));

  WriteLog(LL_ERROR, "  ERROR - Returning error from SQLSetConnectOption");
  return SQL_ERROR;
}

SQLRETURN SQL_API SQLSetConnectAttr(SQLHDBC ConnectionHandle,
                                    SQLINTEGER Attribute,
                                    _In_reads_bytes_opt_(StringLength)
                                        SQLPOINTER Value,
                                    SQLINTEGER StringLength) {
  /*
  The Value parameter claims to be a SQLPOINTER, but it is only a pointer
  in the event that the attribute that is being set is a string type attribute.
  When setting integer type attributes such as SQL_ATTR_AUTOCOMMIT, SQLPOINTER
  is not a pointer, it's a 32 bit integer that is passed by value.
  */

  WriteLog(LL_TRACE, "Entering SQLSetConnectAttr");
  Connection* connection = reinterpret_cast<Connection*>(ConnectionHandle);
  WriteLog(LL_TRACE,
           "  Request to set attribute: " + std::to_string(Attribute));

  if (connection == nullptr) {
    WriteLog(LL_ERROR, "  ERROR: ConnectionHandle is invalid.");
    return SQL_ERROR;
  }

  auto intValue = [&]() {
    return static_cast<SQLUINTEGER>(reinterpret_cast<std::uintptr_t>(Value));
  };

  switch (Attribute) {
    case SQL_ATTR_AUTOCOMMIT: { // 102
      connection->ATTR_AutoCommitMode = static_cast<SQLINTEGER>(intValue());
      break;
    }
    case SQL_ATTR_LOGIN_TIMEOUT: { // 103
      connection->ATTR_LoginTimeout = intValue();
      break;
    }
    case SQL_ATTR_CONNECTION_TIMEOUT: { // 113
      connection->ATTR_ConnectionTimeout = intValue();
      break;
    }
    case SQL_ATTR_ACCESS_MODE: { // 101
      // The driver is used for reads; the mode is only remembered.
      connection->ATTR_AccessMode = intValue();
      break;
    }
    case SQL_ATTR_TXN_ISOLATION: { // 108
      connection->ATTR_TxnIsolation = intValue();
      break;
    }
    case SQL_ATTR_PACKET_SIZE:   // 112
    case SQL_ATTR_QUIET_MODE:    // 111
    case SQL_ATTR_METADATA_ID: { // 10014
      // Accepted and ignored.
      break;
    }
    case SQL_ATTR_ASYNC_ENABLE: { // 4
      if (intValue() != SQL_ASYNC_ENABLE_OFF) {
        connection->setError(ErrorInfo("Option value changed", "01S02"));
        return SQL_SUCCESS_WITH_INFO;
      }
      break;
    }
    case SQL_ATTR_CURRENT_CATALOG: { // 109
      // Sets the default catalog (X-Trino-Catalog) for unqualified names.
      std::string catalog;
      if (Value) {
        if (StringLength == SQL_NTS or StringLength < 0) {
          catalog = std::string(static_cast<const char*>(Value));
        } else {
          catalog =
              std::string(static_cast<const char*>(Value), StringLength);
        }
      }
      connection->setCurrentCatalog(catalog);
      break;
    }
    default: {
      WriteLog(LL_ERROR, "  ERROR: Unsupported attribute in SetConnectAttr.");
      WriteLog(LL_ERROR, "  Attribute is " + std::to_string(Attribute));
      connection->setError(
          ErrorInfo("Optional feature not implemented", "HYC00"));
      return SQL_ERROR;
    }
  }
  WriteLog(LL_TRACE, "  Successful connect attribute setting.");
  return SQL_SUCCESS;
}
