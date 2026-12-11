// SPDX-License-Identifier: MIT
//
// Reader example (command receiver): the embedded device receives a command
// frame in a static RX buffer, parses it and reads the fields with defaults.
// Embedded notes:
// - JsonDoc owns a static token pool (no heap, no std::vector),
// - string values are string_view slices into the RX buffer (no copies),
// - missing / null / wrong-type fields are handled with optional<>.
#include "jsonlib/json.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr char kRxFrame[] =
  R"({"seq":7,"cmd":"set","value":2500,"enabled":true,"config":{"target":12.5,"tags":[true,null,"x"]}})";

}

int main()
{
  jsonlib::JsonDoc doc;
  if (!doc.Parse(kRxFrame, sizeof(kRxFrame) - 1u))
  {
    std::printf("invalid request: %d\n", (int)doc.error());
    return 1;
  }

  jsonlib::JsonValue v = doc.root();

  auto cmd = v["cmd"].Str();
  if (!cmd)
  {
    std::printf("cmd missing or not a string\n");
    return 2;
  }

  const int32_t seq = v["seq"].Int().value_or(0);
  const int32_t value = v["value"].Int().value_or(0);
  const bool enabled = v["enabled"].Bool().value_or(false);
  auto config = v["config"];

#if !JSONLIB_NO_FLOAT
  const float target = config["target"].Float().value_or(0.0f);
#else
  const float target = 0.0f;
#endif
  const bool first_tag = config["tags"][0u].Bool().value_or(false);

  std::printf("seq=%d cmd=%.*s value=%d enabled=%d target=%.2f tag0=%d\n",
              (int)seq, (int)cmd->size(), cmd->data(), (int)value,
              enabled ? 1 : 0, (double)target, first_tag ? 1 : 0);
  return 0;
}
