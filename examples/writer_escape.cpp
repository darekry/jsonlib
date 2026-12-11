// SPDX-License-Identifier: MIT
//
// Writer example (command responder): an error response carries a message
// that may contain quotes, backslashes, newlines or control bytes. The
// builder quotes and escapes string values, so the generated frame stays
// valid JSON.
#include "jsonlib/json.hpp"

#include <cstdio>
#include <string_view>

int main()
{
  char tx[128];

  jsonlib::JsonBuilder b(tx, sizeof(tx));
  {
    auto root = b.Object();
    root["seq"] = 9;
    root["cmd"] = "set";
    root["st"] = "error";
    root["msg"] = "line1\nline2\t\"quoted\"\\";
    root["control"] = std::string_view("A\x01Z", 3u);
  }

  if (!b.ok())
  {
    std::printf("TX buffer too small\n");
    return 1;
  }

  std::printf("%s\n", b.c_str());
  return 0;
}
