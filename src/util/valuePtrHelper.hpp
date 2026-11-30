#pragma once

#include "windowsLean.hpp"
#include <sql.h>
#include <sqlext.h>

#include <cstring>
#include <string>

#include "textEncoding.hpp"

/*
Write a string to the buffer at InfoValuePtr,
and the length of the string to StringLengthPtr.

If InfoValuePtr is null, this still writes a length to
StringLengthPtr anyway. This is used by applications that
want to check the required size of an array before
allocating one.
*/
template <class T>
void writeNullTermStringToPtr(SQLPOINTER InfoValuePtr,
                              std::string s,
                              T* StringLengthPtr) {
  // Text leaves the driver in the application's ANSI code page.
  s                        = utf8ToAnsi(s);
  rsize_t length           = s.length();
  rsize_t nullcharPosition = length + 1;
  if (InfoValuePtr) {
    char* infoCharPtr = reinterpret_cast<char*>(InfoValuePtr);
    // strcpy_s is documented to write a null terminator to the
    // destination character array.
    strcpy_s(infoCharPtr, nullcharPosition, s.c_str());
  }
  if (StringLengthPtr) {
    *StringLengthPtr = static_cast<T>(length);
  }
}

/*
Same as above, but never writes more than bufferLength bytes (including the
null terminator). Returns true when the string had to be truncated, so the
caller can report SQLSTATE 01004.
*/
template <class T>
bool writeNullTermStringToBuffer(SQLPOINTER InfoValuePtr,
                                 std::string s,
                                 SQLLEN bufferLength,
                                 T* StringLengthPtr) {
  s              = utf8ToAnsi(s);
  bool truncated = false;
  if (InfoValuePtr and bufferLength > 0) {
    size_t copyLength = s.length();
    if (copyLength > static_cast<size_t>(bufferLength - 1)) {
      copyLength = static_cast<size_t>(bufferLength - 1);
      truncated  = true;
    }
    char* out = reinterpret_cast<char*>(InfoValuePtr);
    memcpy(out, s.data(), copyLength);
    out[copyLength] = '\0';
  }
  if (StringLengthPtr) {
    *StringLengthPtr = static_cast<T>(s.length());
  }
  return truncated;
}
