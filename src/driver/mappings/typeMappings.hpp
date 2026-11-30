#pragma once

#include "../../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <string>
#include <unordered_map>

extern std::unordered_map<std::string, SQLSMALLINT>
    TRINO_RAW_TYPE_TO_ODBC_TYPE_CODE;

extern std::unordered_map<std::string, SQLLEN>
    TRINO_RAW_TYPE_TO_ODBC_SIZE_BYTES;

extern std::unordered_map<std::string, bool> TRINO_RAW_TYPE_TO_UNSIGNED;

extern std::unordered_map<std::string, SQLSMALLINT>
    TRINO_RAW_TYPE_TO_NUM_PREC_RADIX;

extern std::unordered_map<std::string, SQLCHAR> TRINO_RAW_TYPE_TO_PRECISION;

#include <nlohmann/json.hpp>

/*
Everything an ODBC application needs to know about a result column, derived
from the Trino type. Every Trino type maps to something: types ODBC has no
equivalent for (json, array, map, row, interval, ipaddress, time with time
zone, varbinary, uuid, ...) are exposed as VARCHAR, and their values are
returned as text.
*/
struct OdbcTypeInfo {
    SQLSMALLINT sqlType       = SQL_VARCHAR;
    // SQL_DESC_TYPE: the verbose type (SQL_DATETIME for date/time types).
    SQLSMALLINT verboseType   = SQL_VARCHAR;
    // SQL_DESC_DATETIME_INTERVAL_CODE for date/time types, else 0.
    SQLSMALLINT datetimeSub   = 0;
    // ColumnSize as defined by ODBC (characters for text, digits for
    // numbers, characters of the literal for date/time types).
    SQLULEN columnSize        = 0;
    SQLSMALLINT decimalDigits = 0;
    // Bytes needed to hold a value in its default C type.
    SQLLEN octetLength        = 0;
    SQLLEN displaySize        = 0;
    SQLINTEGER numPrecRadix   = 0;
    bool isUnsigned           = true;
    bool caseSensitive        = false;
    bool fixedPrecScale       = false;
    // The Trino type name, e.g. "varchar" or "decimal".
    std::string typeName;
};

// Unbounded Trino varchar (and text-like types) are reported with this
// length. Large enough for practically all text, small enough for
// applications that allocate buffers from the column size.
constexpr SQLULEN UNBOUNDED_VARCHAR_LENGTH = 65535;

OdbcTypeInfo describeTrinoType(const std::string& rawType,
                               const nlohmann::json& typeArguments);
