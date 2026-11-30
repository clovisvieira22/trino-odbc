#include "trinoExceptions.hpp"

#include <curl/curl.h>

AuthError::AuthError(std::string& message) : std::runtime_error(message) {};

AuthError::AuthError(const char* message) : std::runtime_error(message) {};

TrinoConnectError::TrinoConnectError(const std::string& sqlState,
                                     const std::string& message,
                                     int curlCode)
    : std::runtime_error(message), sqlState(sqlState), curlCode(curlCode) {};

bool TrinoConnectError::isCertificateError() const {
  return curlCode == CURLE_PEER_FAILED_VERIFICATION or
         curlCode == CURLE_SSL_CACERT_BADFILE or
         curlCode == CURLE_SSL_CERTPROBLEM;
}

std::string sqlStateForException(const std::exception& ex) {
  const TrinoConnectError* connectError =
      dynamic_cast<const TrinoConnectError*>(&ex);
  if (connectError) {
    return connectError->sqlState;
  }
  return "HY000";
}
