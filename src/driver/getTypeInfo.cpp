#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <map>
#include <vector>
#include <nlohmann/json.hpp>

#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"

using json = nlohmann::json;

class TypeInfo {
  private:
    std::string typeName;
    SQLSMALLINT dataType;
    SQLINTEGER columnSize;
    std::string literalPrefix;
    std::string literalSuffix;
    std::string createParams;
    SQLSMALLINT nullable;
    SQLSMALLINT caseSensitive;
    SQLSMALLINT searchable;
    SQLSMALLINT unsignedAttribute;
    SQLSMALLINT fixedPrecScale;
    SQLSMALLINT autoUniqueValue;
    std::string localTypeName;
    SQLSMALLINT minimumScale;
    SQLSMALLINT maximumScale;
    SQLSMALLINT sqlDataType;
    SQLSMALLINT sqlDatetimeSub;
    SQLINTEGER numPrecRadix;
    SQLSMALLINT intervalPrecision;

  public:
    TypeInfo(std::string typeName,
             SQLSMALLINT dataType,
             SQLINTEGER columnSize,
             std::string literalPrefix,
             std::string literalSuffix,
             std::string createParams,
             SQLSMALLINT nullable,
             SQLSMALLINT caseSensitive,
             SQLSMALLINT searchable,
             SQLSMALLINT unsignedAttribute,
             SQLSMALLINT fixedPrecScale,
             SQLSMALLINT autoUniqueValue,
             std::string localTypeName,
             SQLSMALLINT minimumScale,
             SQLSMALLINT maximumScale,
             SQLSMALLINT sqlDataType,
             SQLSMALLINT sqlDatetimeSub,
             SQLINTEGER numPrecRadix,
             SQLSMALLINT intervalPrecision) {
      this->typeName          = typeName;
      this->dataType          = dataType;
      this->columnSize        = columnSize;
      this->literalPrefix     = literalPrefix;
      this->literalSuffix     = literalSuffix;
      this->createParams      = createParams;
      this->nullable          = nullable;
      this->caseSensitive     = caseSensitive;
      this->searchable        = searchable;
      this->unsignedAttribute = unsignedAttribute;
      this->fixedPrecScale    = fixedPrecScale;
      this->autoUniqueValue   = autoUniqueValue;
      this->localTypeName     = localTypeName;
      this->minimumScale      = minimumScale;
      this->maximumScale      = maximumScale;
      this->sqlDataType       = sqlDataType;
      this->sqlDatetimeSub    = sqlDatetimeSub;
      this->numPrecRadix      = numPrecRadix;
      this->intervalPrecision = intervalPrecision;
    }

    json toJson() {
      return json::array(
          {typeName,
           dataType,
           columnSize,
           literalPrefix.empty() ? nullptr : json(literalPrefix),
           literalSuffix.empty() ? nullptr : json(literalSuffix),
           createParams.empty() ? nullptr : json(createParams),
           nullable == SQL_NULL_DATA ? nullptr : json(nullable),
           caseSensitive == SQL_NULL_DATA ? nullptr : json(caseSensitive),
           searchable == SQL_NULL_DATA ? nullptr : json(searchable),
           unsignedAttribute == SQL_NULL_DATA ? nullptr
                                              : json(unsignedAttribute),
           fixedPrecScale == SQL_NULL_DATA ? nullptr : json(fixedPrecScale),
           autoUniqueValue == SQL_NULL_DATA ? nullptr : json(autoUniqueValue),
           localTypeName.empty() ? nullptr : json(localTypeName),
           minimumScale == SQL_NULL_DATA ? nullptr : json(minimumScale),
           maximumScale == SQL_NULL_DATA ? nullptr : json(maximumScale),
           sqlDataType == SQL_NULL_DATA ? nullptr : json(sqlDataType),
           sqlDatetimeSub == SQL_NULL_DATA ? nullptr : json(sqlDatetimeSub),
           numPrecRadix == SQL_NULL_DATA ? nullptr : json(numPrecRadix),
           intervalPrecision == SQL_NULL_DATA ? nullptr
                                              : json(intervalPrecision)});
    }
};

// All returns from SQLGetTypeInfo results sets use the exact
// same column definitions. We can hard-code the Trino REST api
// response column signature, because it will be invariant to
// the type info requested. Only the data and row counts are
// different between types.
const json columnDescription = json::parse(R"???(
{
  "columns": [
    {"name": "TYPE_NAME",          "type": "varchar",  "typeSignature": { "rawType": "varchar",  "arguments": [{ "kind": "LONG", "value": 2147483647 }] }},
    {"name": "DATA_TYPE",          "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "COLUMN_SIZE",        "type": "integer",  "typeSignature": { "rawType": "integer",  "arguments": [] }},
    {"name": "LITERAL_PREFIX",     "type": "varchar",  "typeSignature": { "rawType": "varchar",  "arguments": [{ "kind": "LONG", "value": 2147483647 }] }},
    {"name": "LITERAL_SUFFIX",     "type": "varchar",  "typeSignature": { "rawType": "varchar",  "arguments": [{ "kind": "LONG", "value": 2147483647 }] }},
    {"name": "CREATE_PARAMS",      "type": "varchar",  "typeSignature": { "rawType": "varchar",  "arguments": [{ "kind": "LONG", "value": 2147483647 }] }},
    {"name": "NULLABLE",           "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "CASE_SENSITIVE",     "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "SEARCHABLE",         "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "UNSIGNED_ATTRIBUTE", "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "FIXED_PREC_SCALE",   "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "AUTO_UNIQUE_VALUE",  "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "LOCAL_TYPE_NAME",    "type": "varchar",  "typeSignature": { "rawType": "varchar",  "arguments": [{ "kind": "LONG", "value": 2147483647 }] }},
    {"name": "MINIMUM_SCALE",      "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "MAXIMUM_SCALE",      "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "SQL_DATA_TYPE",      "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "SQL_DATETIME_SUB",   "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }},
    {"name": "NUM_PREC_RADIX",     "type": "integer",  "typeSignature": { "rawType": "integer",  "arguments": [] }},
    {"name": "INTERVAL_PRECISION", "type": "smallint", "typeSignature": { "rawType": "smallint", "arguments": [] }}
  ]
}
)???");

// clang-format off
//                                      TYPE NAME,     DATA_TYPE, COLUMN_SIZE, LITERAL_PREFIX, LITERAL_SUFFIX, CREATE_PARAMS,     NULLABLE, CASE_SENSITIVE,     SEARCHABLE, UNSIGNED_ATTRIBUTE, FIXED_PREC_SCALE, AUTO_UNIQUE_VALUE, LOCAL_TYPE_NAME, MINIMUM_SCALE, MAXIMUM_SCALE, SQL_DATA_TYPE, SQL_DATETIME_SUB, NUM_PREC_RADIX, INTERVAL_PRECISION)
// The rows must be ordered by DATA_TYPE (ODBC requirement). ODBC 3 type
// codes are used for dates and times (SQL_TYPE_DATE etc.), as expected by
// ODBC 3 applications such as Tableau.
TypeInfo bitTypeInfo       = TypeInfo(  "boolean",           SQL_BIT,           1,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,       "boolean", SQL_NULL_DATA, SQL_NULL_DATA,       SQL_BIT,    SQL_NULL_DATA,  SQL_NULL_DATA,      SQL_NULL_DATA);
TypeInfo tinyintTypeInfo   = TypeInfo(  "tinyint",       SQL_TINYINT,           3,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,        SQL_FALSE,         SQL_FALSE,       "tinyint",             0,             0,   SQL_TINYINT,    SQL_NULL_DATA,             10,      SQL_NULL_DATA);
TypeInfo bigintTypeInfo    = TypeInfo(   "bigint",        SQL_BIGINT,          19,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,        SQL_FALSE,         SQL_FALSE,        "bigint",             0,             0,    SQL_BIGINT,    SQL_NULL_DATA,             10,      SQL_NULL_DATA);
TypeInfo varbinaryTypeInfo = TypeInfo("varbinary",     SQL_VARBINARY,  2147483647,           "X'",            "'",            "", SQL_NULLABLE,      SQL_FALSE,  SQL_PRED_NONE,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,     "varbinary", SQL_NULL_DATA, SQL_NULL_DATA, SQL_VARBINARY,    SQL_NULL_DATA,  SQL_NULL_DATA,      SQL_NULL_DATA);
TypeInfo charTypeInfo      = TypeInfo(     "char",          SQL_CHAR,       65536,            "'",            "'",      "length", SQL_NULLABLE,       SQL_TRUE, SQL_SEARCHABLE,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,          "char", SQL_NULL_DATA, SQL_NULL_DATA,      SQL_CHAR,    SQL_NULL_DATA,  SQL_NULL_DATA,      SQL_NULL_DATA);
TypeInfo decimalTypeInfo   = TypeInfo(  "decimal",       SQL_DECIMAL,          38,             "",             "","precision,scale", SQL_NULLABLE, SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,         SQL_TRUE,         SQL_FALSE,       "decimal",             0,            38,   SQL_DECIMAL,    SQL_NULL_DATA,             10,      SQL_NULL_DATA);
TypeInfo integerTypeInfo   = TypeInfo(  "integer",       SQL_INTEGER,          10,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,        SQL_FALSE,         SQL_FALSE,       "integer",             0,             0,   SQL_INTEGER,    SQL_NULL_DATA,             10,      SQL_NULL_DATA);
TypeInfo smallintTypeInfo  = TypeInfo( "smallint",      SQL_SMALLINT,           5,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,        SQL_FALSE,         SQL_FALSE,      "smallint",             0,             0,  SQL_SMALLINT,    SQL_NULL_DATA,             10,      SQL_NULL_DATA);
TypeInfo realTypeInfo      = TypeInfo(     "real",          SQL_REAL,          24,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,        SQL_FALSE,         SQL_FALSE,          "real", SQL_NULL_DATA, SQL_NULL_DATA,      SQL_REAL,    SQL_NULL_DATA,              2,      SQL_NULL_DATA);
TypeInfo doubleTypeInfo    = TypeInfo(   "double",        SQL_DOUBLE,          53,             "",             "",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,          SQL_FALSE,        SQL_FALSE,         SQL_FALSE,        "double", SQL_NULL_DATA, SQL_NULL_DATA,    SQL_DOUBLE,    SQL_NULL_DATA,              2,      SQL_NULL_DATA);
TypeInfo varcharTypeInfo   = TypeInfo(  "varchar",       SQL_VARCHAR,  2147483647,            "'",            "'",      "length", SQL_NULLABLE,       SQL_TRUE, SQL_SEARCHABLE,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,       "varchar", SQL_NULL_DATA, SQL_NULL_DATA,   SQL_VARCHAR,    SQL_NULL_DATA,  SQL_NULL_DATA,      SQL_NULL_DATA);
TypeInfo dateTypeInfo      = TypeInfo(     "date",     SQL_TYPE_DATE,          10,       "DATE '",            "'",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,          "date", SQL_NULL_DATA, SQL_NULL_DATA,  SQL_DATETIME,    SQL_CODE_DATE,  SQL_NULL_DATA,      SQL_NULL_DATA);
TypeInfo timeTypeInfo      = TypeInfo(     "time",     SQL_TYPE_TIME,          12,       "TIME '",            "'",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,          "time",             0,             3,  SQL_DATETIME,    SQL_CODE_TIME,  SQL_NULL_DATA,      SQL_NULL_DATA);
TypeInfo timestampTypeInfo = TypeInfo("timestamp",SQL_TYPE_TIMESTAMP,         23,  "TIMESTAMP '",            "'",            "", SQL_NULLABLE,      SQL_FALSE, SQL_PRED_BASIC,      SQL_NULL_DATA,        SQL_FALSE,     SQL_NULL_DATA,     "timestamp",             0,             3,  SQL_DATETIME, SQL_CODE_TIMESTAMP, SQL_NULL_DATA,      SQL_NULL_DATA);
// clang-format on


static SQLRETURN getTypeInfoImpl(Statement* statement, SQLSMALLINT DataType) {
  // Ordered by DATA_TYPE.
  std::vector<TypeInfo*> allTypes = {&bitTypeInfo,
                                     &tinyintTypeInfo,
                                     &bigintTypeInfo,
                                     &varbinaryTypeInfo,
                                     &charTypeInfo,
                                     &decimalTypeInfo,
                                     &integerTypeInfo,
                                     &smallintTypeInfo,
                                     &realTypeInfo,
                                     &doubleTypeInfo,
                                     &varcharTypeInfo,
                                     &dateTypeInfo,
                                     &timeTypeInfo,
                                     &timestampTypeInfo};

  // Map ODBC 2 codes and Unicode variants onto what Trino has.
  SQLSMALLINT wanted = DataType;
  switch (DataType) {
    case SQL_DATE:
      wanted = SQL_TYPE_DATE;
      break;
    case SQL_TIME:
      wanted = SQL_TYPE_TIME;
      break;
    case SQL_TIMESTAMP:
      wanted = SQL_TYPE_TIMESTAMP;
      break;
    case SQL_WVARCHAR:
    case SQL_WLONGVARCHAR:
    case SQL_LONGVARCHAR:
      wanted = SQL_VARCHAR;
      break;
    case SQL_WCHAR:
      wanted = SQL_CHAR;
      break;
    case SQL_NUMERIC:
      wanted = SQL_DECIMAL;
      break;
    case SQL_FLOAT:
      wanted = SQL_DOUBLE;
      break;
    case SQL_LONGVARBINARY:
    case SQL_BINARY:
      wanted = SQL_VARBINARY;
      break;
    default:
      break;
  }

  json rows = json::array();
  for (TypeInfo* typeInfo : allTypes) {
    json row = typeInfo->toJson();
    if (DataType == SQL_ALL_TYPES or row[1].get<int>() == wanted) {
      rows.push_back(row);
    }
  }

  json typeResponse    = columnDescription;
  typeResponse["data"] = rows;
  // Start from a clean result set, as for any other query.
  statement->trinoQuery->reset();
  statement->setFetchedPosition(-1);
  statement->rowsReturned    = 0;
  statement->hasPreparedText = false;
  statement->trinoQuery->sideloadResponse(typeResponse);
  statement->executed = true;
  WriteLog(LL_TRACE,
           "  SQLGetTypeInfo returning " + std::to_string(rows.size()) +
               " rows for type id: " + std::to_string(DataType));
  return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLGetTypeInfo(SQLHSTMT StatementHandle,
                                 SQLSMALLINT DataType) {
  WriteLog(LL_TRACE, "Entering SQLGetTypeInfo");
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  try {
    return getTypeInfoImpl(statement, DataType);
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR, "  ERROR in SQLGetTypeInfo: " + std::string(ex.what()));
    statement->setError(ErrorInfo(std::string("SQLGetTypeInfo: ") + ex.what(),
                                  "HY000"));
    return SQL_ERROR;
  }
}
