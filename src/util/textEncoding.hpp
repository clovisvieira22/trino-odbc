#pragma once
#include <string>

/*
This driver only exports the ANSI ("A") ODBC functions. When a Unicode
application such as Tableau talks to it, the Windows Driver Manager
converts every string between UTF-16 and the system ANSI code page
(Windows-1252 on a Brazilian or US Windows). Trino, on the other hand,
speaks UTF-8.

So text coming from the application is in the ANSI code page and must be
turned into UTF-8 before it is sent to Trino, and text coming back from
Trino must be turned into the ANSI code page before it is handed to the
application. Without this, "São Paulo" shows up as "SÃ£o Paulo".

Characters that do not exist in the ANSI code page are replaced with '?'.
Pure ASCII strings are returned unchanged without any conversion work.
*/
std::string ansiToUtf8(const std::string& text);
std::string utf8ToAnsi(const std::string& text);
