#include "../common/clock.h"
#include "../common/towns.h"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace fam;
int main() {
  auto first = [](const char *q) { auto t = find_towns(q); return t.empty() ? std::string("-") : t[0].label; };
  auto t = find_towns("90210");
  assert(t[0].label == "Beverly Hills, California" && fabsf(t[0].lat - 34.09f) < 0.1f && fabsf(t[0].lon + 118.41f) < 0.1f && std::string(t[0].zone) == "America/Los_Angeles");
  assert(first("10001") == "New York, New York" && first("10001-1234") == "New York, New York" && first("00501") == "Holtsville, New York" && first("99999") == "-");
  assert(first("Salem, OR") == "Salem, Oregon" && first("salem oregon") == "Salem, Oregon" && find_towns("Salem").size() == 5 && find_towns("Salem OR").size() == 1);
  assert(first("st. paul mn") == "Saint Paul, Minnesota" && first("Fort Worth") == "Fort Worth, Texas" && first("mt. pleasant, mi") == "Mount Pleasant, Michigan");
  assert(first("Kansas City") == "Kansas City, Missouri" && first("new york") == "New York, New York" && first("Chicago") == "Chicago, Illinois");
  assert(first("Philadel") == "Philadelphia, Pennsylvania" && first("Zzyzzq") == "-" && first("") == "-" && first(",") == "-" && first("12") == "-");
  // Every town: its zone is one the clock knows, and it is somewhere in the US.
  int towns = 0;
  char state[3] = "";
  for (const char *p = PLACES + 1; *p; p = strchr(p, '\n') + 1) {
    if (*p == '#') { state[0] = p[1]; state[1] = p[2]; bool known = false; for (auto &s : STATES) known |= !strcmp(s[0], state); assert(known); continue; }
    const char *eq = strchr(p, '=');
    float lat = three(eq + 2) / 100.0f - 90, lon = three(eq + 5) / 100.0f - 180;
    assert(us_zone(zone_name(eq[1])).hours != 0 && lat > 12 && lat < 72 && (lon < -64 || lon > 140));
    towns++;
  }
  auto a = std::chrono::steady_clock::now();
  for (int i = 0; i < 10; i++) find_towns("Saint Something");
  std::cout << towns << " towns, a search takes " << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - a).count() / 10.0 << " ms on this PC\n";
  std::cout << "towns: all checks passed\n";
}
