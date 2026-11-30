#pragma once

#include "../../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>
#include <vector>

#include "../../trinoAPIWrapper/connectionConfig.hpp"
#include "../config/driverConfig.hpp"
#include "handleErrorInfo.hpp"
#include "statementHandle.hpp"

class Connection {
  private:
    EnvironmentConfig* environmentConfig = nullptr;
    ErrorInfo errorInfo;

  public:
    Connection(EnvironmentConfig* environmentConfig);
    ~Connection();
    void configure(DriverConfig config);
    bool connected                     = false;
    ConnectionConfig* connectionConfig = nullptr;
    // Reported by SQLGetInfo(SQL_DATA_SOURCE_NAME / SQL_USER_NAME).
    std::string dsnName;
    std::string userName;
    std::string currentCatalog;
    void disconnect();

    SQLINTEGER ATTR_AutoCommitMode     = SQL_AUTOCOMMIT_ON;
    SQLUINTEGER ATTR_LoginTimeout      = 0;
    SQLUINTEGER ATTR_ConnectionTimeout = 0;
    SQLUINTEGER ATTR_AccessMode        = SQL_MODE_READ_WRITE;
    SQLUINTEGER ATTR_TxnIsolation      = SQL_TXN_READ_UNCOMMITTED;

    // Default catalog sent as X-Trino-Catalog. Empty: none.
    void setCurrentCatalog(const std::string& catalog);
    std::string getCurrentCatalog();

    std::string getServerVersion();
    void setError(ErrorInfo errorInfo);
    ErrorInfo getError();

    void checkInputs(DriverConfig config);
};
