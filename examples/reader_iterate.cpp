// SPDX-License-Identifier: MIT
//
// Reader example (command receiver): walk an array carried by a received
// command without allocation. Cursors process items sequentially, which is
// the only efficient access pattern in span mode (indexed access re-scans).
#include "jsonlib/json.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr char kRxFrame[] =
  R"({"seq":9,"cmd":"set_all","items":[{"ch":"alpha","value":1200},{"ch":"beta","value":500},{"ch":"gamma","value":"Z"},{"ch":"delta","value":null}]})";

}

int main()
{
  jsonlib::JsonDoc doc;
  if (!doc.Parse(kRxFrame, sizeof(kRxFrame) - 1u))
  {
    std::printf("invalid request: %d\n", (int)doc.error());
    return 1;
  }

  jsonlib::JsonValue root = doc.root();
  jsonlib::JsonValue items = root["items"];
  if (!items.IsArray())
  {
    std::printf("items is not an array\n");
    return 2;
  }

  char cmd[24];
  jsonlib::JsonCopyStr(cmd, sizeof(cmd), root["cmd"].Str().value_or(""));

  size_t numbers = 0u;
  size_t strings = 0u;
  size_t skipped = 0u;

  jsonlib::JsonArrayCursor array(items);
  jsonlib::JsonValue item;
  while (array.Next(item))
  {
    if (!item.IsObject())
    {
      skipped++;
      continue;
    }

    jsonlib::JsonObjectCursor members(item);
    std::string_view key;
    jsonlib::JsonValue value;
    while (members.Next(key, value))
    {
      if (key != "value")
      {
        continue;
      }
      if (!value.Exists() || value.IsNull())
      {
        skipped++;
      }
      else if (value.Int())
      {
        numbers++;
      }
      else if (value.Str())
      {
        strings++;
      }
      else
      {
        skipped++;
      }
    }
  }

  std::printf("seq=%d cmd=%s numbers=%zu strings=%zu skipped=%zu\n",
              (int)root["seq"].Int().value_or(0), cmd, numbers, strings,
              skipped);
  return 0;
}
