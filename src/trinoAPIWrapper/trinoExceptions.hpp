#pragma once

#include <stdexcept>
#include <string>

class AuthError : public std::runtime_error {
  public:
    explicit AuthError(std::string& message);
    explicit AuthError(const char* message);
};

/*
An error talking to the Trino server that carries the ODBC SQLSTATE an
application should see:
  08001 - the server could not be reached (network, TLS, certificate)
  28000 - the server rejected the user name or password
  HY000 - anything else
*/
class TrinoConnectError : public std::runtime_error {
  public:
    TrinoConnectError(const std::string& sqlState,
                      const std::string& message,
                      int curlCode = 0);
    std::string sqlState;
    // The libcurl error code when the failure came from libcurl, else 0.
    int curlCode = 0;
    // True when the server's TLS certificate was rejected.
    bool isCertificateError() const;
};

// The SQLSTATE to report for an exception thrown inside the driver.
std::string sqlStateForException(const std::exception& ex);
