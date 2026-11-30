#include "connHandle.hpp"

Connection::Connection(EnvironmentConfig* environmentConfig) {
  this->environmentConfig = environmentConfig;
}

Connection::~Connection() {
  if (this->connectionConfig) {
    delete this->connectionConfig;
  }
}

void Connection::disconnect() {
  if (this->connectionConfig) {
    this->connectionConfig->disconnect();
  }
}

std::string Connection::getServerVersion() {
  if (!this->connectionConfig) {
    return "";
  }
  return this->connectionConfig->getTrinoServerVersion();
}

void Connection::checkInputs(DriverConfig config) {
  if (config.getHostname().empty()) {
    throw std::invalid_argument("hostname cannot be empty");
  } else if (config.getPortNum() <= 0) {
    throw std::invalid_argument("port must be greater than zero");
  }
}

void Connection::configure(DriverConfig config) {
  // This instantiates a driver config object on the heap.
  // The destructor will clean it up if that's happened.
  checkInputs(config);
  if (this->connectionConfig) {
    delete this->connectionConfig;
    this->connectionConfig = nullptr;
  }
  this->dsnName  = config.getDSN();
  this->userName = config.getUser();

  this->connectionConfig = new ConnectionConfig(config.getHostname(),
                                                config.getPortNum(),
                                                config.getAuthMethodEnum(),
                                                config.getDSN(),
                                                config.getOidcDiscoveryUrl(),
                                                config.getClientId(),
                                                config.getClientSecret(),
                                                config.getOidcScope(),
                                                config.getGrantType(),
                                                config.getTokenEndpoint(),
                                                config.getUser(),
                                                config.getPassword(),
                                                config.getSslVerify());
  if (!this->currentCatalog.empty()) {
    this->connectionConfig->setRequestHeader("X-Trino-Catalog",
                                             this->currentCatalog);
  }
  try {
    // Prove the server is reachable and accepts the credentials now, so
    // the application gets a clear error at connect time.
    this->connectionConfig->verifyConnection();
  } catch (...) {
    delete this->connectionConfig;
    this->connectionConfig = nullptr;
    throw;
  }
}

void Connection::setError(ErrorInfo errorInfo) {
  this->errorInfo = errorInfo;
}

ErrorInfo Connection::getError() {
  return this->errorInfo;
}

void Connection::setCurrentCatalog(const std::string& catalog) {
  this->currentCatalog = catalog;
  if (this->connectionConfig) {
    if (catalog.empty()) {
      this->connectionConfig->clearRequestHeader("X-Trino-Catalog");
    } else {
      this->connectionConfig->setRequestHeader("X-Trino-Catalog", catalog);
    }
  }
}

std::string Connection::getCurrentCatalog() {
  return this->currentCatalog;
}
