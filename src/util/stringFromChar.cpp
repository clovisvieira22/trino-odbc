#include "stringFromChar.hpp"

#include <cstring>

#include "textEncoding.hpp"

/*
Turn a string handed to us by the application (through the Driver Manager)
into a std::string. Applications use the ANSI code page, while everything
inside the driver and on the wire to Trino is UTF-8, so the text is
converted here. A null pointer yields an empty string.
*/
static std::string stringFromRaw(const char* text, long textLength) {
  if (text == nullptr) {
    return "";
  }
  // Sometimes textLength is the actual length. Other times it's
  // a value that indicates the string is null terminated
  long inputLength = (textLength == CHAR_IS_NTS or textLength < 0)
                         ? static_cast<long>(strlen(text))
                         : textLength;

  return ansiToUtf8(std::string(text, inputLength));
}

std::string stringFromChar(unsigned char* text, long textLength) {
  return stringFromRaw(reinterpret_cast<const char*>(text), textLength);
}

std::string stringFromChar(char* text, long textLength) {
  return stringFromRaw(text, textLength);
}
