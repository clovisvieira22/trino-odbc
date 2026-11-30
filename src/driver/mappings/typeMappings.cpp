#include "typeMappings.hpp"

std::unordered_map<std::string, SQLSMALLINT> TRINO_RAW_TYPE_TO_ODBC_TYPE_CODE =
    {
        std::make_pair("bigint", SQL_BIGINT),
        std::make_pair("integer", SQL_INTEGER),
        std::make_pair("smallint", SQL_SMALLINT),
        std::make_pair("tinyint", SQL_TINYINT),
        std::make_pair("double", SQL_DOUBLE),
        std::make_pair("real", SQL_REAL),
        std::make_pair("boolean", SQL_BIT),
        std::make_pair("varchar", SQL_VARCHAR),
        std::make_pair("uuid", SQL_GUID),
        std::make_pair("decimal", SQL_DECIMAL),
        std::make_pair("date", SQL_TYPE_DATE),
        std::make_pair("time", SQL_TYPE_TIME),
        std::make_pair("timestamp", SQL_TYPE_TIMESTAMP),
        std::make_pair("timestamp with time zone", SQL_TYPE_TIMESTAMP),
};

std::unordered_map<std::string, SQLLEN> TRINO_RAW_TYPE_TO_ODBC_SIZE_BYTES = {
    std::make_pair("bigint", 8),
    std::make_pair("integer", 4),
    std::make_pair("smallint", 2),
    std::make_pair("tinyint", 1),
    std::make_pair("double", 8),
    std::make_pair("real", 4),
    std::make_pair("boolean", 1),
    std::make_pair("varchar", SQL_NO_TOTAL),
    std::make_pair("uuid", sizeof(SQLGUID)),
    std::make_pair("decimal", SQL_NO_TOTAL),
    std::make_pair("date", sizeof(SQL_DATE_STRUCT)),
    std::make_pair("time", sizeof(SQL_TIME_STRUCT)),
    std::make_pair("timestamp", sizeof(SQL_TIMESTAMP_STRUCT)),
    std::make_pair("timestamp with time zone", sizeof(SQL_TIMESTAMP_STRUCT)),
};

/*
Trino integers are all signed (true). If the integers are unsigned in the
source, trino will convert them to the next largest size of signed integer, or
a decimal if it wouldn't fit into an int64.

All other types are unsigned (false).
*/
std::unordered_map<std::string, bool> TRINO_RAW_TYPE_TO_UNSIGNED = {
    std::make_pair("bigint", false),
    std::make_pair("integer", false),
    std::make_pair("smallint", false),
    std::make_pair("tinyint", false),
    std::make_pair("double", false),
    std::make_pair("real", false),
    std::make_pair("boolean", true),
    std::make_pair("varchar", true),
    std::make_pair("uuid", true),
    std::make_pair("decimal", false),
    std::make_pair("date", true),
    std::make_pair("time", true),
    std::make_pair("timestamp", true),
    std::make_pair("timestamp with time zone", true),
};

/*
  Decimal is the numeric type that supports base-10 number systems.
  All other types specify precision in base-2.
*/
std::unordered_map<std::string, SQLSMALLINT> TRINO_RAW_TYPE_TO_NUM_PREC_RADIX =
    {
        std::make_pair("decimal", 10),
        std::make_pair("bigint", 2),
        std::make_pair("integer", 2),
        std::make_pair("smallint", 2),
        std::make_pair("tinyint", 2),
        std::make_pair("double", 2),
        std::make_pair("float", 2),
};

/*
  Precision for these types is all in base-2 units (bits of precision).
  Decimal precision is base-10, but varies per column. We can't use a
  lookup table for decimals.
*/
std::unordered_map<std::string, SQLCHAR> TRINO_RAW_TYPE_TO_PRECISION = {
    std::make_pair("bigint", 64),
    std::make_pair("integer", 32),
    std::make_pair("smallint", 16),
    std::make_pair("tinyint", 8),
    std::make_pair("double", 53),
    std::make_pair("float", 24),
};

static long long firstLongArgument(const nlohmann::json& typeArguments,
                                   size_t index,
                                   long long fallback) {
  try {
    if (typeArguments.is_array() and typeArguments.size() > index) {
      const nlohmann::json& arg = typeArguments[index];
      if (arg.contains("value") and arg["value"].is_number_integer()) {
        return arg["value"].get<long long>();
      }
    }
  } catch (const std::exception&) {
  }
  return fallback;
}

OdbcTypeInfo describeTrinoType(const std::string& rawType,
                               const nlohmann::json& typeArguments) {
  OdbcTypeInfo t;
  t.typeName = rawType;

  auto integral = [&](SQLSMALLINT sqlType, SQLULEN digits, SQLLEN bytes) {
    t.sqlType        = sqlType;
    t.verboseType    = sqlType;
    t.columnSize     = digits;
    t.octetLength    = bytes;
    t.displaySize    = static_cast<SQLLEN>(digits) + 1;
    t.numPrecRadix   = 10;
    t.isUnsigned     = false;
    t.fixedPrecScale = true;
  };
  auto text = [&](SQLSMALLINT sqlType, SQLULEN length) {
    t.sqlType       = sqlType;
    t.verboseType   = sqlType;
    t.columnSize    = length;
    t.octetLength   = static_cast<SQLLEN>(length);
    t.displaySize   = static_cast<SQLLEN>(length);
    t.caseSensitive = true;
  };

  if (rawType == "boolean") {
    t.sqlType     = SQL_BIT;
    t.verboseType = SQL_BIT;
    t.columnSize  = 1;
    t.octetLength = 1;
    t.displaySize = 1;
  } else if (rawType == "tinyint") {
    integral(SQL_TINYINT, 3, 1);
  } else if (rawType == "smallint") {
    integral(SQL_SMALLINT, 5, 2);
  } else if (rawType == "integer") {
    integral(SQL_INTEGER, 10, 4);
  } else if (rawType == "bigint") {
    integral(SQL_BIGINT, 19, 8);
    t.displaySize = 20;
  } else if (rawType == "real") {
    t.sqlType      = SQL_REAL;
    t.verboseType  = SQL_REAL;
    t.columnSize   = 24;
    t.octetLength  = 4;
    t.displaySize  = 14;
    t.numPrecRadix = 2;
    t.isUnsigned   = false;
  } else if (rawType == "double") {
    t.sqlType      = SQL_DOUBLE;
    t.verboseType  = SQL_DOUBLE;
    t.columnSize   = 53;
    t.octetLength  = 8;
    t.displaySize  = 24;
    t.numPrecRadix = 2;
    t.isUnsigned   = false;
  } else if (rawType == "decimal") {
    long long precision = firstLongArgument(typeArguments, 0, 38);
    long long scale     = firstLongArgument(typeArguments, 1, 0);
    t.sqlType           = SQL_DECIMAL;
    t.verboseType       = SQL_DECIMAL;
    t.columnSize        = static_cast<SQLULEN>(precision);
    t.decimalDigits     = static_cast<SQLSMALLINT>(scale);
    t.octetLength       = static_cast<SQLLEN>(precision) + 2;
    t.displaySize       = static_cast<SQLLEN>(precision) + 2;
    t.numPrecRadix      = 10;
    t.isUnsigned        = false;
    t.fixedPrecScale    = true;
  } else if (rawType == "varchar") {
    long long length = firstLongArgument(
        typeArguments, 0, static_cast<long long>(UNBOUNDED_VARCHAR_LENGTH));
    if (length <= 0 or
        length > static_cast<long long>(UNBOUNDED_VARCHAR_LENGTH)) {
      length = static_cast<long long>(UNBOUNDED_VARCHAR_LENGTH);
    }
    text(SQL_VARCHAR, static_cast<SQLULEN>(length));
  } else if (rawType == "char") {
    long long length = firstLongArgument(typeArguments, 0, 1);
    if (length <= 0 or
        length > static_cast<long long>(UNBOUNDED_VARCHAR_LENGTH)) {
      length = static_cast<long long>(UNBOUNDED_VARCHAR_LENGTH);
    }
    text(SQL_CHAR, static_cast<SQLULEN>(length));
  } else if (rawType == "date") {
    t.sqlType     = SQL_TYPE_DATE;
    t.verboseType = SQL_DATETIME;
    t.datetimeSub = SQL_CODE_DATE;
    t.columnSize  = 10;
    t.octetLength = sizeof(SQL_DATE_STRUCT);
    t.displaySize = 10;
  } else if (rawType == "time") {
    t.sqlType     = SQL_TYPE_TIME;
    t.verboseType = SQL_DATETIME;
    t.datetimeSub = SQL_CODE_TIME;
    t.columnSize  = 8;
    t.octetLength = sizeof(SQL_TIME_STRUCT);
    t.displaySize = 8;
  } else if (rawType == "timestamp" or rawType == "timestamp with time zone") {
    // Default timestamp precision in Trino is 3 (milliseconds). ODBC
    // timestamps hold at most nanoseconds.
    long long precision = firstLongArgument(typeArguments, 0, 3);
    if (precision < 0) {
      precision = 0;
    }
    if (precision > 9) {
      precision = 9;
    }
    t.sqlType       = SQL_TYPE_TIMESTAMP;
    t.verboseType   = SQL_DATETIME;
    t.datetimeSub   = SQL_CODE_TIMESTAMP;
    t.columnSize    = 19 + (precision > 0 ? precision + 1 : 0);
    t.decimalDigits = static_cast<SQLSMALLINT>(precision);
    t.octetLength   = sizeof(SQL_TIMESTAMP_STRUCT);
    t.displaySize   = static_cast<SQLLEN>(t.columnSize);
  } else if (rawType == "uuid") {
    text(SQL_VARCHAR, 36);
  } else {
    // json, array, map, row, interval types, ipaddress, varbinary,
    // time with time zone, geometry, HyperLogLog, ... : returned as text.
    text(SQL_VARCHAR, UNBOUNDED_VARCHAR_LENGTH);
  }
  return t;
}
