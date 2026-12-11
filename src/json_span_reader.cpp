// SPDX-License-Identifier: MIT
#include "jsonlib/json_span_reader.hpp"

namespace jsonlib {

std::string_view JsonSpan::full() const
{
  if (!valid())
  {
    return {};
  }
  return view;
}

std::string_view JsonSpan::content() const
{
  if (!valid())
  {
    return {};
  }
  if (type != JsonSpanType::String)
  {
    return full();
  }
  if (view.size() < 2u)
  {
    return {};
  }
  return detail::Slice(view, 1u, view.size() - 2u);
}

namespace detail {

void SkipWhitespace(std::string_view &text)
{
  size_t i = 0u;
  while ((i < text.size()) && IsWhitespace(text[i]))
  {
    i++;
  }
  text.remove_prefix(i);
}

bool ScanString(std::string_view &text, std::string_view &content,
                JsonReadError &err)
{
  if (text.empty() || (text.front() != '"'))
  {
    err = JsonReadError::Syntax;
    return false;
  }
  size_t i = 1u;
  const size_t n = text.size();
  while (i < n)
  {
    const char c = text[i];
    if (c == '"')
    {
      content = detail::Slice(text, 1u, i - 1u);
      text.remove_prefix(i + 1u);
      err = JsonReadError::None;
      return true;
    }
    if (c == '\\')
    {
      i++;
      if (i >= n)
      {
        err = JsonReadError::Partial;
        return false;
      }
      const char esc = text[i];
      switch (esc)
      {
        case '"':
        case '/':
        case '\\':
        case 'b':
        case 'f':
        case 'r':
        case 'n':
        case 't':
          i++;
          continue;
        case 'u':
          i++;
          for (int k = 0; k < 4; k++)
          {
            if (i >= n)
            {
              err = JsonReadError::Partial;
              return false;
            }
            if (!IsHexDigit(text[i]))
            {
              err = JsonReadError::Syntax;
              return false;
            }
            i++;
          }
          continue;
        default:
          err = JsonReadError::Syntax;
          return false;
      }
    }
    if ((unsigned char)c < 0x20u)
    {
      err = JsonReadError::Syntax;
      return false;
    }
    i++;
  }
  err = JsonReadError::Partial;
  return false;
}

bool ScanValue(std::string_view &text, int depth, JsonSpan &out,
               JsonReadError &err)
{
  SkipWhitespace(text);
  if (text.empty())
  {
    err = JsonReadError::Partial;
    return false;
  }
  const char c = text.front();
  if (c == '"')
  {
    const std::string_view start = text;
    std::string_view content;
    if (!ScanString(text, content, err))
    {
      return false;
    }
    out = JsonSpan{ detail::Slice(start, 0u, start.size() - text.size()),
                    JsonSpanType::String };
    err = JsonReadError::None;
    return true;
  }
  if ((c == '{') || (c == '['))
  {
    if (depth >= JSONLIB_JSON_MAX_DEPTH)
    {
      err = JsonReadError::TooDeep;
      return false;
    }
    const char *const start = text.data();
    const bool is_object = (c == '{');
    const char close = is_object ? '}' : ']';
    text.remove_prefix(1u);
    SkipWhitespace(text);
    if (text.empty())
    {
      err = JsonReadError::Partial;
      return false;
    }
    if (text.front() == close)
    {
      text.remove_prefix(1u);
      out = JsonSpan{ std::string_view(start, (size_t)(text.data() - start)),
                      is_object ? JsonSpanType::Object : JsonSpanType::Array };
      err = JsonReadError::None;
      return true;
    }
    for (;;)
    {
      if (is_object)
      {
        std::string_view key_content;
        if (!ScanString(text, key_content, err))
        {
          return false;
        }
        SkipWhitespace(text);
        if (text.empty())
        {
          err = JsonReadError::Partial;
          return false;
        }
        if (text.front() != ':')
        {
          err = JsonReadError::Syntax;
          return false;
        }
        text.remove_prefix(1u);
      }
      JsonSpan value;
      if (!ScanValue(text, depth + 1, value, err))
      {
        return false;
      }
      SkipWhitespace(text);
      if (text.empty())
      {
        err = JsonReadError::Partial;
        return false;
      }
      if (text.front() == ',')
      {
        text.remove_prefix(1u);
        SkipWhitespace(text);
        if (text.empty())
        {
          err = JsonReadError::Partial;
          return false;
        }
        continue;
      }
      if (text.front() == close)
      {
        text.remove_prefix(1u);
        out = JsonSpan{ std::string_view(start, (size_t)(text.data() - start)),
                        is_object ? JsonSpanType::Object
                                  : JsonSpanType::Array };
        err = JsonReadError::None;
        return true;
      }
      err = JsonReadError::Syntax;
      return false;
    }
  }
  if ((c == '-') || IsDigit(c) || (c == 't') || (c == 'f') || (c == 'n'))
  {
    const std::string_view start = text;
    size_t i = 0u;
    while ((i < start.size()) && !IsValueDelimiter(start[i]))
    {
      i++;
    }
    if (i >= start.size())
    {
      err = JsonReadError::Partial;
      return false;
    }
    const std::string_view raw = detail::Slice(start, 0u, i);
    if (!ValidatePrimitive(raw))
    {
      err = JsonReadError::Syntax;
      return false;
    }
    out = JsonSpan{ raw, JsonSpanType::Primitive };
    text.remove_prefix(i);
    err = JsonReadError::None;
    return true;
  }
  err = JsonReadError::Syntax;
  return false;
}

bool ParseDocument(std::string_view json, JsonSpan &root, JsonReadError &err)
{
  std::string_view text = json;
  SkipWhitespace(text);
  if (text.empty())
  {
    err = JsonReadError::Syntax;
    return false;
  }
  JsonSpan value;
  if (!ScanValue(text, 0, value, err))
  {
    return false;
  }
  SkipWhitespace(text);
  if (!text.empty())
  {
    err = JsonReadError::Syntax;
    return false;
  }
  root = value;
  err = JsonReadError::None;
  return true;
}

bool FindMember(const JsonSpan &object, std::string_view key, JsonSpan &out)
{
  if (!object.valid() || (object.type != JsonSpanType::Object))
  {
    return false;
  }
  std::string_view pos = detail::DropFront(object.view, 1u);
  JsonSpan value;
  std::string_view found;
  while (NextMember(object, pos, found, value))
  {
    if (found == key)
    {
      out = value;
      return true;
    }
  }
  return false;
}

bool FindElement(const JsonSpan &array, size_t index, JsonSpan &out)
{
  if (!array.valid() || (array.type != JsonSpanType::Array))
  {
    return false;
  }
  std::string_view pos = detail::DropFront(array.view, 1u);
  size_t current = 0u;
  JsonSpan value;
  while (NextElement(array, pos, value))
  {
    if (current == index)
    {
      out = value;
      return true;
    }
    current++;
  }
  return false;
}

bool NextElement(const JsonSpan &array, std::string_view &pos, JsonSpan &out)
{
  if (!array.valid() || (array.type != JsonSpanType::Array))
  {
    return false;
  }
  SkipWhitespace(pos);
  if (pos.empty())
  {
    return false;
  }
  if (pos.front() == ',')
  {
    pos.remove_prefix(1u);
    SkipWhitespace(pos);
    if (pos.empty())
    {
      return false;
    }
  }
  JsonReadError err = JsonReadError::None;
  if (!ScanValue(pos, 0, out, err))
  {
    pos = {};
    return false;
  }
  return true;
}

bool NextMember(const JsonSpan &object, std::string_view &pos,
                std::string_view &key, JsonSpan &out)
{
  if (!object.valid() || (object.type != JsonSpanType::Object))
  {
    return false;
  }
  SkipWhitespace(pos);
  if (pos.empty())
  {
    return false;
  }
  if (pos.front() == ',')
  {
    pos.remove_prefix(1u);
    SkipWhitespace(pos);
    if (pos.empty())
    {
      return false;
    }
  }
  std::string_view key_content;
  JsonReadError err = JsonReadError::None;
  if (!ScanString(pos, key_content, err))
  {
    pos = {};
    return false;
  }
  SkipWhitespace(pos);
  if (pos.empty() || (pos.front() != ':'))
  {
    pos = {};
    return false;
  }
  pos.remove_prefix(1u);
  if (!ScanValue(pos, 0, out, err))
  {
    pos = {};
    return false;
  }
  key = key_content;
  return true;
}

size_t CountEntries(const JsonSpan &container)
{
  if (!container.valid())
  {
    return 0u;
  }
  size_t count = 0u;
  if (container.type == JsonSpanType::Array)
  {
    std::string_view pos = detail::DropFront(container.view, 1u);
    JsonSpan value;
    while (NextElement(container, pos, value))
    {
      count++;
    }
  }
  else if (container.type == JsonSpanType::Object)
  {
    std::string_view pos = detail::DropFront(container.view, 1u);
    JsonSpan value;
    std::string_view key;
    while (NextMember(container, pos, key, value))
    {
      count++;
    }
  }
  return count;
}

}
}
