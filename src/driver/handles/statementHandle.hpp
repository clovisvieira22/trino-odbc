#pragma once
#include "../../util/windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <functional>

#include "descriptorHandle.hpp"
#include "handleErrorInfo.hpp"

#include "../../trinoAPIWrapper/connectionConfig.hpp"
#include "../../trinoAPIWrapper/trinoQuery.hpp"

class Statement {
  private:
    void columnsChangedCallback(TrinoQuery* trinoQuery);
    // SQLFetch needs us to keep track of our position in iterating
    // the results so subsequent calls to fetch can return data
    // starting at the right place. We start at position 0, which
    // indicates that no rows are ready to process.
    SQLLEN fetchedPosition = -1;
    ErrorInfo errorInfo;

    // Trino Query ID
    std::string queryId;

  public:
    Statement(ConnectionConfig* connectionConfig);
    ~Statement();
    // Has this statement been executed?
    bool executed = false;
    // Did we confirm execution of this statement to SQLFetch?
    bool fetchExecuteConfirmed = false;
    // The underlying trino query utility class.
    TrinoQuery* trinoQuery;
    // SQLGetData can be called several times for the same character
    // column to read a long value in pieces. These remember which column
    // was read last and how many bytes of it were already returned.
    // They are reset whenever the cursor moves.
    SQLUSMALLINT getDataColumn = 0;
    size_t getDataOffset       = 0;

    // Text given to SQLPrepare. It is sent to Trino by SQLExecute, or
    // earlier by ensurePreparedQueryStarted() when the application asks
    // for result metadata before executing.
    std::string preparedText;
    bool hasPreparedText = false;
    // True when the prepared text was already sent to Trino for metadata
    // and SQLExecute has not consumed that run yet.
    bool executedEarly = false;

    // SQL_ATTR_MAX_ROWS (0 = no limit) and how many rows the current
    // result set has returned so far.
    SQLULEN maxRows      = 0;
    SQLULEN rowsReturned = 0;
    // SQL_ATTR_QUERY_TIMEOUT in seconds. Stored and reported only.
    SQLULEN queryTimeout = 0;

    // The method used in SQLFetch for polling trino.
    TrinoQueryPollMode fetchPollMode = UntilNewData;

    // The ODBC protocol assumes these descriptors are
    // instantiated on all statements.
    Descriptor* appRowDesc;
    Descriptor* impRowDesc;
    Descriptor* appParamDesc;
    Descriptor* impParamDesc;

    // SQL_CLOSE: close the cursor, keep bindings and the prepared text.
    void reset();
    // SQL_UNBIND: release all column bindings.
    void unbindColumns();
    void terminate();
    Descriptor* getRowDescriptor();
    Descriptor* getParamDescriptor();
    SQLLEN getFetchedPosition();
    void setFetchedPosition(SQLLEN pos);

    void setError(ErrorInfo errorInfo);
    ErrorInfo getError();

    void setQueryId(const std::string& id);
};

/*
For a catalog function or a query that was just sent to Trino: wait until
Trino reports the result columns (or the query finishes), and turn a failed
query into SQL_ERROR. Applications expect errors from the execute call
itself, not an empty result set later.
*/
SQLRETURN waitForResultColumns(Statement* statement, SQLRETURN ret);

/*
Metadata calls on a prepared but not yet executed statement need the result
columns, which Trino only reports for a running query. Start the query now;
SQLExecute will then reuse it. Does nothing in every other situation.
*/
void ensurePreparedQueryStarted(Statement* statement);
