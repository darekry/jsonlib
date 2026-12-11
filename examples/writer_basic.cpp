// SPDX-License-Identifier: MIT
//
// Writer example (command responder): build a response to a received command
// in a fixed TX buffer and print the generated frame.
// Embedded notes:
// - the builder never allocates; the caller supplies the buffer,
// - RAII object/array scopes close JSON automatically,
// - always check ok() before handing the buffer to the transport.
#include "jsonlib/json.hpp"

#include <cstdio>

int main()
{
  char tx[256];

  jsonlib::JsonBuilder b(tx, sizeof(tx));
  {
    auto root = b.Object();
    root["seq"] = 7;
    root["cmd"] = "set";
    root["st"] = "ok";
    {
      auto result = root["result"].Object();
      result["value"] = 2500;
      result["enabled"] = true;
      {
        auto issues = result["issues"].Array();
        issues.Object()["code"] = 3;
        issues.Object()["code"] = 7;
      }
    }
  }

  if (!b.ok())
  {
    std::printf("TX buffer too small\n");
    return 1;
  }

  std::printf("%s\n", b.c_str());
  return 0;
}
