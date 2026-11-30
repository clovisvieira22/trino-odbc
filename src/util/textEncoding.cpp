#include "textEncoding.hpp"

#include "windowsLean.hpp"

static bool isAscii(const std::string& text) {
  for (unsigned char c : text) {
    if (c >= 0x80) {
      return false;
    }
  }
  return true;
}

#ifdef _WIN32
static std::string convertCodePage(const std::string& text,
                                   UINT fromCodePage,
                                   UINT toCodePage) {
  int wideLength = MultiByteToWideChar(fromCodePage,
                                       0,
                                       text.data(),
                                       static_cast<int>(text.size()),
                                       nullptr,
                                       0);
  if (wideLength <= 0) {
    return text;
  }
  std::wstring wide(static_cast<size_t>(wideLength), L'\0');
  MultiByteToWideChar(fromCodePage,
                      0,
                      text.data(),
                      static_cast<int>(text.size()),
                      wide.data(),
                      wideLength);

  int outLength = WideCharToMultiByte(
      toCodePage, 0, wide.data(), wideLength, nullptr, 0, nullptr, nullptr);
  if (outLength <= 0) {
    return text;
  }
  std::string out(static_cast<size_t>(outLength), '\0');
  WideCharToMultiByte(toCodePage,
                      0,
                      wide.data(),
                      wideLength,
                      out.data(),
                      outLength,
                      nullptr,
                      nullptr);
  return out;
}
#endif

std::string ansiToUtf8(const std::string& text) {
  if (isAscii(text)) {
    return text;
  }
#ifdef _WIN32
  return convertCodePage(text, CP_ACP, CP_UTF8);
#else
  return text;
#endif
}

std::string utf8ToAnsi(const std::string& text) {
  if (isAscii(text)) {
    return text;
  }
#ifdef _WIN32
  return convertCodePage(text, CP_UTF8, CP_ACP);
#else
  return text;
#endif
}
