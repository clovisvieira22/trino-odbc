#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include "../util/valuePtrHelper.hpp"
#include "../util/writeLog.hpp"
#include "handles/connHandle.hpp"


SQLRETURN SQL_API SQLGetConnectAttr(
    SQLHDBC ConnectionHandle,
    SQLINTEGER Attribute,
    _Out_writes_opt_(_Inexpressible_(BufferLength)) SQLPOINTER Value,
    SQLINTEGER BufferLength,
    _Out_opt_ SQLINTEGER* StringLengthPtr) {
  WriteLog(LL_TRACE, "Entering SQLGetConnectAttr");
  WriteLog(LL_TRACE,
           "  Application is requesting connection attribute: " +
               std::to_string(Attribute));
  Connection* connection = reinterpret_cast<Connection*>(ConnectionHandle);
  if (connection == nullptr) {
    return SQL_INVALID_HANDLE;
  }
  auto setInt = [&](SQLUINTEGER value) {
    if (Value) {
      *reinterpret_cast<SQLUINTEGER*>(Value) = value;
    }
    if (StringLengthPtr) {
      *StringLengthPtr = sizeof(SQLUINTEGER);
    }
  };

  switch (Attribute) {
    case SQL_ATTR_CONNECTION_DEAD: { // 1209
      setInt(connection->connected ? SQL_CD_FALSE : SQL_CD_TRUE);
      break;
    }
    case SQL_ATTR_AUTOCOMMIT: { // 102
      setInt(static_cast<SQLUINTEGER>(connection->ATTR_AutoCommitMode));
      break;
    }
    case SQL_ATTR_LOGIN_TIMEOUT: { // 103
      setInt(connection->ATTR_LoginTimeout);
      break;
    }
    case SQL_ATTR_CONNECTION_TIMEOUT: { // 113
      setInt(connection->ATTR_ConnectionTimeout);
      break;
    }
    case SQL_ATTR_ACCESS_MODE: { // 101
      setInt(connection->ATTR_AccessMode);
      break;
    }
    case SQL_ATTR_TXN_ISOLATION: { // 108
      setInt(connection->ATTR_TxnIsolation);
      break;
    }
    case SQL_ATTR_ASYNC_ENABLE: { // 4
      setInt(SQL_ASYNC_ENABLE_OFF);
      break;
    }
    case SQL_ATTR_METADATA_ID: { // 10014
      setInt(SQL_FALSE);
      break;
    }
    case SQL_ATTR_PACKET_SIZE: { // 112
      setInt(0);
      break;
    }
    case SQL_ATTR_CURRENT_CATALOG: { // 109
      // Empty means no default catalog: names must be fully qualified.
      writeNullTermStringToBuffer(Value,
                                  connection->getCurrentCatalog(),
                                  BufferLength,
                                  StringLengthPtr);
      break;
    }
    default: {
      WriteLog(LL_ERROR,
               "  ERROR: Application is requesting unimplemented connection "
               "attribute: " +
                   std::to_string(Attribute));
      connection->setError(
          ErrorInfo("Optional feature not implemented", "HYC00"));
      return SQL_ERROR;
    }
  }
  return SQL_SUCCESS;
}
