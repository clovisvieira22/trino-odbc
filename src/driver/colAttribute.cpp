#include "../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <string>

#include "../trinoAPIWrapper/trinoExceptions.hpp"
#include "../util/valuePtrHelper.hpp"
#include "../util/writeLog.hpp"
#include "handles/statementHandle.hpp"
#include "mappings/typeMappings.hpp"

/*
NumericAttributePtr is an SQLLEN* on 64-bit Windows and an SQLPOINTER on
32-bit, where SQLLEN is 32 bits. Writing an SQLLEN is correct for both.
Writing only 32 bits on 64-bit Windows would leave garbage in the upper half.
*/
static SQLRETURN colAttributeImpl(Statement* statement,
                                  SQLUSMALLINT ColumnNumber,
                                  SQLUSMALLINT FieldIdentifier,
                                  SQLPOINTER CharacterAttributePtr,
                                  SQLSMALLINT BufferLength,
                                  SQLSMALLINT* StringLengthPtr,
                                  SQLLEN* NumericAttributePtr) {
  ensurePreparedQueryStarted(statement);
  const std::vector<ColumnDescription>& columns =
      statement->trinoQuery->getColumnDescriptions();
  if (statement->trinoQuery->hasError()) {
    return SQL_ERROR;
  }

  auto setNumber = [&](SQLLEN value) {
    if (NumericAttributePtr) {
      *NumericAttributePtr = value;
    }
    return SQL_SUCCESS;
  };
  auto setString = [&](const std::string& value) -> SQLRETURN {
    bool truncated = writeNullTermStringToBuffer(
        CharacterAttributePtr, value, BufferLength, StringLengthPtr);
    if (truncated) {
      statement->setError(ErrorInfo("String data, right truncated", "01004"));
      return SQL_SUCCESS_WITH_INFO;
    }
    return SQL_SUCCESS;
  };

  if (FieldIdentifier == SQL_DESC_COUNT or
      FieldIdentifier == SQL_COLUMN_COUNT) {
    return setNumber(static_cast<SQLLEN>(columns.size()));
  }
  if (ColumnNumber < 1 or ColumnNumber > columns.size()) {
    statement->setError(ErrorInfo("Invalid descriptor index", "07009"));
    return SQL_ERROR;
  }

  const ColumnDescription& column = columns.at(ColumnNumber - 1);
  OdbcTypeInfo t =
      describeTrinoType(column.getRawType(), column.getTypeArguments());

  switch (FieldIdentifier) {
    case SQL_DESC_CONCISE_TYPE: // 2
      return setNumber(t.sqlType);
    case SQL_DESC_TYPE: // 1002
      return setNumber(t.verboseType);
    case SQL_DESC_DATETIME_INTERVAL_CODE: // 1007
      return setNumber(t.datetimeSub);
    case SQL_COLUMN_LENGTH:  // 3
    case SQL_DESC_LENGTH:    // 1003
      return setNumber(static_cast<SQLLEN>(t.columnSize));
    case SQL_COLUMN_PRECISION: // 4
    case SQL_DESC_PRECISION:   // 1005
      return setNumber(static_cast<SQLLEN>(t.columnSize));
    case SQL_COLUMN_SCALE: // 5
    case SQL_DESC_SCALE:   // 1006
      return setNumber(t.decimalDigits);
    case SQL_DESC_DISPLAY_SIZE: // 6
      return setNumber(t.displaySize);
    case SQL_DESC_OCTET_LENGTH: // 1013
      return setNumber(t.octetLength);
    case SQL_DESC_NUM_PREC_RADIX: // 32
      return setNumber(t.numPrecRadix);
    case SQL_DESC_UNSIGNED: // 8
      return setNumber(t.isUnsigned ? SQL_TRUE : SQL_FALSE);
    case SQL_DESC_FIXED_PREC_SCALE: // 9
      return setNumber(t.fixedPrecScale ? SQL_TRUE : SQL_FALSE);
    case SQL_DESC_CASE_SENSITIVE: // 12
      return setNumber(t.caseSensitive ? SQL_TRUE : SQL_FALSE);
    case SQL_COLUMN_NULLABLE: // 7
    case SQL_DESC_NULLABLE:   // 1008
      return setNumber(SQL_NULLABLE);
    case SQL_DESC_UPDATABLE: // 10
      return setNumber(SQL_ATTR_READONLY);
    case SQL_DESC_AUTO_UNIQUE_VALUE: // 11
      return setNumber(SQL_FALSE);
    case SQL_DESC_SEARCHABLE: // 13
      return setNumber(SQL_PRED_SEARCHABLE);
    case SQL_DESC_UNNAMED: // 1012
      return setNumber(SQL_NAMED);
    case SQL_DESC_TYPE_NAME:  // 14
      return setString(t.typeName);
    case SQL_DESC_LOCAL_TYPE_NAME: // 29
      return setString(t.typeName);
    case SQL_COLUMN_NAME:          // 1
    case SQL_DESC_NAME:            // 1011
    case SQL_DESC_LABEL:           // 18
    case SQL_DESC_BASE_COLUMN_NAME: // 22
      return setString(column.getName());
    case SQL_DESC_TABLE_NAME:      // 15
    case SQL_DESC_BASE_TABLE_NAME: // 23
    case SQL_DESC_SCHEMA_NAME:     // 16
    case SQL_DESC_CATALOG_NAME:    // 17
      // Trino does not report where a result column comes from.
      return setString("");
    case SQL_DESC_LITERAL_PREFIX: // 27
    case SQL_DESC_LITERAL_SUFFIX: // 28
      if (t.sqlType == SQL_VARCHAR or t.sqlType == SQL_CHAR) {
        return setString("'");
      }
      return setString("");
    default: {
      WriteLog(LL_ERROR,
               "  ERROR: Unhandled Column attribute type: " +
                   std::to_string(FieldIdentifier));
      statement->setError(
          ErrorInfo("Invalid descriptor field identifier", "HY091"));
      return SQL_ERROR;
    }
  }
}

#pragma warning(push)
/*
The CharacterAttributePtr and NumericAttributePtr fields may
be unused if they aren't relevant to the requested attribute/column.
This is a documented expectation for these out parameters, so we'll
disable the warning about returning uninitialized memory in an out
parameter.
https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlcolattribute-function
*/
#pragma warning(disable : 6101)

/*
 The signature of this function differs between 64-bit and 32-bit
 targets. For 32-bit, NumericAttributePtr is a SQLPOINTER, but for
 64-bit, its a SQLLEN*.
 */
#if defined(_WIN64)
SQLRETURN SQL_API SQLColAttribute(SQLHSTMT StatementHandle,
                                  SQLUSMALLINT ColumnNumber,
                                  SQLUSMALLINT FieldIdentifier,
                                  _Out_writes_bytes_opt_(BufferLength)
                                      SQLPOINTER CharacterAttributePtr,
                                  SQLSMALLINT BufferLength,
                                  _Out_opt_ SQLSMALLINT* StringLengthPtr,
                                  _Out_opt_ SQLLEN* NumericAttributePtr) {
#else
SQLRETURN SQL_API SQLColAttribute(SQLHSTMT StatementHandle,
                                  SQLUSMALLINT ColumnNumber,
                                  SQLUSMALLINT FieldIdentifier,
                                  _Out_writes_bytes_opt_(BufferLength)
                                      SQLPOINTER CharacterAttributePtr,
                                  SQLSMALLINT BufferLength,
                                  _Out_opt_ SQLSMALLINT* StringLengthPtr,
                                  _Out_opt_ SQLPOINTER NumericAttributePtr) {
#endif
#pragma warning(pop)
  WriteLog(LL_TRACE, "Entering SQLColAttribute");
  WriteLog(LL_TRACE,
           "  Column " + std::to_string(ColumnNumber) + ", field " +
               std::to_string(FieldIdentifier));
  if (!StatementHandle) {
    return SQL_INVALID_HANDLE;
  }
  Statement* statement = reinterpret_cast<Statement*>(StatementHandle);
  try {
    return colAttributeImpl(statement,
                            ColumnNumber,
                            FieldIdentifier,
                            CharacterAttributePtr,
                            BufferLength,
                            StringLengthPtr,
                            reinterpret_cast<SQLLEN*>(NumericAttributePtr));
  } catch (const std::exception& ex) {
    WriteLog(LL_ERROR, "  ERROR in SQLColAttribute: " + std::string(ex.what()));
    statement->setError(ErrorInfo(std::string("SQLColAttribute: ") + ex.what(),
                                  sqlStateForException(ex)));
    return SQL_ERROR;
  }
}
