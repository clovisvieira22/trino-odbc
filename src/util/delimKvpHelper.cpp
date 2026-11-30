#include "delimKvpHelper.hpp"

#include "stringTrim.hpp"
#include <algorithm>
#include <sstream>


std::map<std::string, std::string>
parseKVPsFromNullDelimChars(const char* kvpChars) {
  std::map<std::string, std::string> kvps;

  if (!kvpChars) {
    return kvps;
  }

  const char* keyStart = kvpChars;

  while (*keyStart != '\0') {
    const char* separator = keyStart;
    // Attributes are separated by an equals sign.
    while (*separator != '=' and *separator != '\0') {
      separator++;
    }

    if (*separator == '\0') {
      // This shouldn't happen. KVPs need an equals sign.
      break;
    }

    std::string key(keyStart, separator - keyStart);

    const char* valueStart = separator + 1;
    const char* valueEnd   = valueStart;

    // Find the next null character indicating the end
    // of the value
    while (*valueEnd != '\0') {
      valueEnd++;
    }

    std::string value(valueStart, valueEnd - valueStart);

    kvps[key] = value;
    keyStart  = valueEnd + 1;
  }

  return kvps;
}

std::string toLowercase(std::string s) {
  // This only works for ASCII text
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return std::tolower(c);
  });
  return s;
}

std::string stripQuotes(std::string s, char quoteChar) {
  // Only strip quotes if they're on both ends of the string.
  if (!s.empty() and s.front() == quoteChar and s.back() == quoteChar) {
    s.erase(s.begin());
    s.pop_back();
  }
  return s;
}

std::map<std::string, std::string>
parseKVPsFromDelimStr(const std::string& kvpStr,
                      char delim,
                      bool lowercaseKeys,
                      bool trimKeysWhitespace,
                      bool stripDoubleQuotes) {
  std::map<std::string, std::string> kvps;

  if (kvpStr.empty()) {
    return kvps;
  }

  const char* keyStart = kvpStr.c_str();

  while (*keyStart != delim and *keyStart != '\0') {
    const char* separator = keyStart;
    // Attributes are separated by an equals sign.
    while (*separator != '=' and *separator != delim and *separator != '\0') {
      separator++;
    }
    if (*separator == delim or *separator == '\0') {
      // This shoudn't happen. KVPs require an equals sign.
      break;
    }

    std::string key(keyStart, separator - keyStart);

    const char* valueStart = separator + 1;
    const char* valueEnd   = valueStart;

    // Find the next null character indicating the end
    // of the value
    while (*valueEnd != delim and *valueEnd != '\0') {
      valueEnd++;
    }

    std::string value(valueStart, valueEnd - valueStart);

    // We might want to remove any whitespace from the keys
    if (trimKeysWhitespace) {
      trim(key);
    }

    if (stripDoubleQuotes) {
      key   = stripQuotes(key, '"');
      value = stripQuotes(value, '"');
    }

    if (lowercaseKeys) {
      key = toLowercase(key);
    }

    kvps[key] = value;
    if (*valueEnd == '\0') {
      // Do not step past the terminating null character.
      break;
    }
    keyStart = valueEnd + 1;
  }

  return kvps;
}

std::map<std::string, std::string>
parseKVPsFromSemicolonDelimStr(const std::string& kvpStr) {
  /*
  ODBC connection string grammar: key=value pairs separated by ';'. A value
  may be wrapped in braces, as in PWD={a;b=c}, so it can hold ';' and '='.
  Inside braces, '}}' stands for a literal '}'. Keys are lowercased and
  trimmed. Empty segments (";;", a leading or trailing ';') are skipped.
  */
  std::map<std::string, std::string> kvps;
  size_t i       = 0;
  const size_t n = kvpStr.size();

  while (i < n) {
    // Skip separators and leading whitespace.
    while (i < n and (kvpStr[i] == ';' or kvpStr[i] == ' ' or
                      kvpStr[i] == '\t')) {
      i++;
    }
    if (i >= n) {
      break;
    }

    size_t keyStart = i;
    while (i < n and kvpStr[i] != '=' and kvpStr[i] != ';') {
      i++;
    }
    std::string key = kvpStr.substr(keyStart, i - keyStart);
    trim(key);
    if (i >= n or kvpStr[i] == ';') {
      // A key without '=' is malformed. Ignore it.
      continue;
    }
    i++; // Skip '='

    std::string value;
    // Allow whitespace before an opening brace.
    size_t probe = i;
    while (probe < n and kvpStr[probe] == ' ') {
      probe++;
    }
    if (probe < n and kvpStr[probe] == '{') {
      i = probe + 1;
      while (i < n) {
        if (kvpStr[i] == '}') {
          if (i + 1 < n and kvpStr[i + 1] == '}') {
            value.push_back('}');
            i += 2;
            continue;
          }
          i++; // Closing brace
          break;
        }
        value.push_back(kvpStr[i]);
        i++;
      }
      // Skip anything up to the next separator.
      while (i < n and kvpStr[i] != ';') {
        i++;
      }
    } else {
      size_t valueStart = i;
      while (i < n and kvpStr[i] != ';') {
        i++;
      }
      value = kvpStr.substr(valueStart, i - valueStart);
    }

    if (!key.empty()) {
      kvps[toLowercase(key)] = value;
    }
  }

  return kvps;
}

std::map<std::string, std::string>
parseKVPsFromCommaDelimStr(const std::string& kvpStr, bool forceLowercaseKeys) {
  char delimiter          = ',';
  bool lowercaseKeys      = forceLowercaseKeys;
  bool trimKeysWhitespace = true;
  bool stripDoubleQuotes  = true;
  return parseKVPsFromDelimStr(
      kvpStr, delimiter, lowercaseKeys, trimKeysWhitespace, stripDoubleQuotes);
}

std::string
encodeMapToCommaDelimString(const std::map<std::string, std::string>& map) {
  std::ostringstream oss;
  for (auto it = map.begin(); it != map.end(); it++) {
    oss << it->first << "=" << it->second;
    if (std::next(it) != map.end()) {
      oss << ", ";
    }
  }
  return oss.str();
}
