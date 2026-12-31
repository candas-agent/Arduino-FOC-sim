// Judges the lines that sketches/targeted_chip_numbers sent on the serial port of an ESP32 (.github/workflows/esp32.yml): numbers < text > checks
// Exit code: 1 if one failed
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
static FILE* out = stdout;
#include "reference.h"
int main() {
  bool done = false;
  for (std::string s; std::getline(std::cin, s);) {
    if (!s.empty() && s.back() == '\r') s.pop_back();
    done |= s == "DONE";
    const size_t k = s.find("# FUNCTION ");
    if (k != std::string::npos) { std::istringstream in(s.substr(k + 11)); function(in); }
    else fprintf(out, "%s\n", s.c_str());
  }
  worstOf();
  if (!done || worst.empty()) check(false, "runs to its end", "the program did not end, or sent nothing");
  return failed ? 1 : 0;
}
