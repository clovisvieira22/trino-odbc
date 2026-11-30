#include "statementHandle.hpp"
#include <functional>
#include <string>

#include "../mappings/typeMappings.hpp"

#include "../../util/writeLog.hpp"

void Statement::columnsChangedCallback(TrinoQuery* trinoQuery) {
  /*
  It's important to update the row descriptors whenever the query returns
  information about the column contents.
  */
  Descriptor* rowDescriptor = this->getRowDescriptor();
  // Use 1-based indexing, since column 0 is used to hold the bookmark data.
  int i = 1;
  for (const ColumnDescription& colDescription :
       trinoQuery->getColumnDescriptions()) {
    DescriptorField field = rowDescriptor->getField(i);
    OdbcTypeInfo typeInfo = describeTrinoType(colDescription.getRawType(),
                                              colDescription.getTypeArguments());
    field.columnName       = colDescription.getName();
    field.trinoRawTypeName = colDescription.getRawType();
    // Trino does not say whether a result column can be NULL, so assume
    // it can.
    field.nullable     = SQL_NULLABLE;
    field.odbcDataType = typeInfo.sqlType;
    field.isUnsigned   = typeInfo.isUnsigned;
    field.numPrecRadix = typeInfo.numPrecRadix;
    field.length       = static_cast<SQLINTEGER>(typeInfo.columnSize);
    field.octetLength  = typeInfo.octetLength;
    field.scale        = static_cast<SQLCHAR>(typeInfo.decimalDigits);
    field.precision    = static_cast<SQLCHAR>(
        typeInfo.columnSize > 255 ? 255 : typeInfo.columnSize);
    this->getRowDescriptor()->setField(i, field);
    i++;
  }
}

Statement::Statement(ConnectionConfig* connectionConfig) {
  this->trinoQuery   = new TrinoQuery(connectionConfig);
  this->impParamDesc = new Descriptor();
  this->impRowDesc   = new Descriptor();
  // Application descriptors are managed by the application,
  // and thus the driver is not responsible for allocating
  // them or managing their memory.
  this->appParamDesc = this->impParamDesc;
  this->appRowDesc   = this->impRowDesc;

  // Register a callback for times when column data has changed.
  this->trinoQuery->registerColumnDataChangeCallback(std::bind(
      &Statement::columnsChangedCallback, this, std::placeholders::_1));

  // Register a callback to reset cursor position when a new query is posted.
  this->trinoQuery->registerPostCallback(
      [this](TrinoQuery*) {
        this->fetchedPosition = -1;
        this->rowsReturned    = 0;
        this->getDataColumn   = 0;
        this->getDataOffset   = 0;
        // A new query starts with a clean diagnostic area.
        this->errorInfo = ErrorInfo();
      });
}

Statement::~Statement() {
  delete this->trinoQuery;
  // We can free memory for the implementation descriptors,
  // but should not free the application descriptors because
  // those are allocated by and managed by the application.
  delete this->impParamDesc;
  delete this->impRowDesc;
}

/*
Reset gets this statement ready to be used again.
*/
void Statement::reset() {
  this->executed              = false;
  this->fetchExecuteConfirmed = false;
  this->fetchedPosition       = -1;
  this->executedEarly         = false;
  this->rowsReturned          = 0;
  this->getDataColumn         = 0;
  this->getDataOffset         = 0;
  // Closing the cursor stops the query on the server if it is still
  // running (e.g. the application only read the first rows).
  try {
    this->trinoQuery->terminate();
  } catch (const std::exception& ex) {
    WriteLog(LL_WARN,
             "  Could not terminate query on close: " + std::string(ex.what()));
  }
  this->trinoQuery->reset();
  // Per ODBC, SQL_CLOSE keeps column bindings and parameters. They are
  // released by SQL_UNBIND and SQL_RESET_PARAMS.
}

void Statement::unbindColumns() {
  Descriptor* rowDescriptor = this->getRowDescriptor();
  for (SQLSMALLINT i = 0; i < rowDescriptor->getFieldCount(); i++) {
    DescriptorField field       = rowDescriptor->getField(i);
    field.bufferPtr             = nullptr;
    field.bufferStrLenOrIndPtr  = nullptr;
    field.bufferLength          = -1;
    field.bufferCDataType       = SQL_UNKNOWN_TYPE;
    rowDescriptor->setField(i, field);
  }
}

/*
Terminate stops an in-flight query immediately. It also
gets called just before freeing the statement handle as
a saftey mechanism to make sure any in-flight queries
aren't left hanging after the statement is freed.
*/
void Statement::terminate() {
  this->trinoQuery->terminate();
}

/*
If the application provides their own descriptor,
we will ignore the default one we are providing
within the driver.
*/
Descriptor* Statement::getRowDescriptor() {
  if (this->appRowDesc) {
    return this->appRowDesc;
  } else {
    return this->impRowDesc;
  }
}

Descriptor* Statement::getParamDescriptor() {
  /*
  If the application provides their own descriptor,
  we will ignore the default one we are providing
  within the driver.
  */
  if (this->appParamDesc) {
    return this->appParamDesc;
  } else {
    return this->impParamDesc;
  }
}

SQLLEN Statement::getFetchedPosition() {
  return this->fetchedPosition;
}

void Statement::setFetchedPosition(SQLLEN pos) {
  // SQL_ATTR_ROWS_FETCHED_PTR is a row *count*, written by SQLFetch.
  this->fetchedPosition = pos;
  this->getDataColumn   = 0;
  this->getDataOffset   = 0;
}

void Statement::setError(ErrorInfo errorInfo) {
  this->errorInfo = errorInfo;
}

ErrorInfo Statement::getError() {
  return this->errorInfo;
}

void Statement::setQueryId(const std::string& id) {
  queryId = id;
}

SQLRETURN waitForResultColumns(Statement* statement, SQLRETURN ret) {
  if (ret != SQL_SUCCESS and ret != SQL_SUCCESS_WITH_INFO) {
    return ret;
  }
  if (not statement->trinoQuery->hasColumnData() and
      not statement->trinoQuery->getIsCompleted()) {
    statement->trinoQuery->poll(UntilColumnsLoaded);
  }
  if (statement->trinoQuery->hasError()) {
    return SQL_ERROR;
  }
  return ret;
}

void ensurePreparedQueryStarted(Statement* statement) {
  if (statement->hasPreparedText and not statement->executed and
      not statement->executedEarly and
      statement->getParamDescriptor()->getFieldCount() <= 1) {
    WriteLog(LL_DEBUG, "  Starting prepared query to read its metadata");
    statement->trinoQuery->setQuery(statement->preparedText);
    statement->trinoQuery->post();
    statement->executedEarly = true;
    waitForResultColumns(statement, SQL_SUCCESS);
  }
}
