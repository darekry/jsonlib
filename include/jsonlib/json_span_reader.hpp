// SPDX-License-Identifier: MIT
#ifndef JSONLIB_JSON_SPAN_READER_HPP
#define JSONLIB_JSON_SPAN_READER_HPP

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "jsonlib/config.hpp"

namespace jsonlib {

enum class JsonReadError : uint8_t
{
  None = 0,
  Syntax,
  Partial,
  NoMemory,
  TooDeep,
};

enum class JsonSpanType : uint8_t
{
  None = 0,
  Object,
  Array,
  String,
  Primitive,
};

/* Non-owning slice of one JSON token. Containers cover the braces, strings
 * cover the quotes; content() strips the quotes for strings. */
struct JsonSpan
{
  std::string_view view{};
  JsonSpanType type = JsonSpanType::None;

  bool valid() const
  {
    return view.data() != nullptr;
  }

  size_t size() const
  {
    return view.size();
  }

  std::string_view full() const;
  std::string_view content() const;
};

namespace detail {

inline bool IsDigit(char c)
{
  return (c >= '0') && (c <= '9');
}

inline bool IsHexDigit(char c)
{
  return IsDigit(c) || ((c >= 'a') && (c <= 'f')) ||
         ((c >= 'A') && (c <= 'F'));
}

inline bool IsWhitespace(char c)
{
  return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n');
}

/* Non-throwing string_view slicing. Out-of-range arguments return an empty
 * view instead of throwing std::out_of_range like string_view::substr. */
inline std::string_view Slice(std::string_view text, size_t pos,
                              size_t count) noexcept
{
  if (pos >= text.size())
  {
    return {};
  }
  const size_t avail = text.size() - pos;
  const size_t n = (count < avail) ? count : avail;
  return std::string_view(text.data() + pos, n);
}

inline std::string_view DropFront(std::string_view text, size_t count) noexcept
{
  if (count == 0u)
  {
    return text;
  }
  if (count >= text.size())
  {
    return {};
  }
  return std::string_view(text.data() + count, text.size() - count);
}

inline bool IsValueDelimiter(char c)
{
  return IsWhitespace(c) || (c == ',') || (c == ']') || (c == '}');
}

/* Strict JSON number grammar:
 * -?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)? */
inline bool ValidateNumber(std::string_view text)
{
  size_t i = 0u;
  const size_t n = text.size();
  if ((i < n) && (text[i] == '-'))
  {
    i++;
  }
  if (i >= n)
  {
    return false;
  }
  if (text[i] == '0')
  {
    i++;
  }
  else if ((text[i] >= '1') && (text[i] <= '9'))
  {
    do
    {
      i++;
    } while ((i < n) && IsDigit(text[i]));
  }
  else
  {
    return false;
  }
  if ((i < n) && (text[i] == '.'))
  {
    i++;
    if ((i >= n) || !IsDigit(text[i]))
    {
      return false;
    }
    while ((i < n) && IsDigit(text[i]))
    {
      i++;
    }
  }
  if ((i < n) && ((text[i] == 'e') || (text[i] == 'E')))
  {
    i++;
    if ((i < n) && ((text[i] == '+') || (text[i] == '-')))
    {
      i++;
    }
    if ((i >= n) || !IsDigit(text[i]))
    {
      return false;
    }
    while ((i < n) && IsDigit(text[i]))
    {
      i++;
    }
  }
  return i == n;
}

inline bool ValidatePrimitive(std::string_view text)
{
  const char *p = text.data();
  const size_t n = text.size();
  if (((n == 4u) && ((memcmp(p, "true", 4u) == 0) ||
                     (memcmp(p, "null", 4u) == 0))) ||
      ((n == 5u) && (memcmp(p, "false", 5u) == 0)))
  {
    return true;
  }
  return ValidateNumber(text);
}

void SkipWhitespace(std::string_view &text);

bool ScanString(std::string_view &text, std::string_view &content,
                JsonReadError &err);
bool ScanValue(std::string_view &text, int depth, JsonSpan &out,
               JsonReadError &err);
bool ParseDocument(std::string_view json, JsonSpan &root, JsonReadError &err);

bool FindMember(const JsonSpan &object, std::string_view key, JsonSpan &out);
bool FindElement(const JsonSpan &array, size_t index, JsonSpan &out);
size_t CountEntries(const JsonSpan &container);

bool NextElement(const JsonSpan &array, std::string_view &pos, JsonSpan &out);
bool NextMember(const JsonSpan &object, std::string_view &pos,
                std::string_view &key, JsonSpan &out);

}
}

#endif
