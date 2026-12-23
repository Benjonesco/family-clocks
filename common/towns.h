// Finds a US town by ZIP code or name in the clock's own list (places.h). No ESPHome types in here, so it can be tested
// on a PC (tests/test_towns.cpp).
#pragma once
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>
#include "places.h"

namespace fam {

struct Town { std::string label; float lat, lon; const char *zone; int size; };

inline const char *const STATES[][2] = {
    {"AK", "Alaska"}, {"AL", "Alabama"}, {"AR", "Arkansas"}, {"AZ", "Arizona"}, {"CA", "California"}, {"CO", "Colorado"},
    {"CT", "Connecticut"}, {"DC", "Washington DC"}, {"DE", "Delaware"}, {"FL", "Florida"}, {"GA", "Georgia"}, {"GU", "Guam"},
    {"HI", "Hawaii"}, {"IA", "Iowa"}, {"ID", "Idaho"}, {"IL", "Illinois"}, {"IN", "Indiana"}, {"KS", "Kansas"}, {"KY", "Kentucky"},
    {"LA", "Louisiana"}, {"MA", "Massachusetts"}, {"MD", "Maryland"}, {"ME", "Maine"}, {"MI", "Michigan"}, {"MN", "Minnesota"},
    {"MO", "Missouri"}, {"MP", "Northern Marianas"}, {"MS", "Mississippi"}, {"MT", "Montana"}, {"NC", "North Carolina"},
    {"ND", "North Dakota"}, {"NE", "Nebraska"}, {"NH", "New Hampshire"}, {"NJ", "New Jersey"}, {"NM", "New Mexico"}, {"NV", "Nevada"},
    {"NY", "New York"}, {"OH", "Ohio"}, {"OK", "Oklahoma"}, {"OR", "Oregon"}, {"PA", "Pennsylvania"}, {"PR", "Puerto Rico"},
    {"RI", "Rhode Island"}, {"SC", "South Carolina"}, {"SD", "South Dakota"}, {"TN", "Tennessee"}, {"TX", "Texas"}, {"UT", "Utah"},
    {"VA", "Virginia"}, {"VI", "Virgin Islands"}, {"VT", "Vermont"}, {"WA", "Washington"}, {"WI", "Wisconsin"}, {"WV", "West Virginia"},
    {"WY", "Wyoming"}};

// Small letters and single spaces only, with the usual short forms, so "St. Paul" and "saint paul" are the same.
inline std::string plain(const char *in, size_t n) {
  std::string out, word;
  for (size_t i = 0; i <= n; i++) {
    char c = i < n ? in[i] : ' ';
    if (isalnum((unsigned char) c)) { word += (char) tolower((unsigned char) c); continue; }
    if (c == '\'' || c == '.') continue;
    if (word.empty()) continue;
    if (word == "saint") word = "st";
    if (word == "mount") word = "mt";
    if (word == "fort") word = "ft";
    if (!out.empty()) out += ' ';
    out += word;
    word.clear();
  }
  return out;
}
inline int three(const char *p) { return ((p[0] - 42) * 84 + p[1] - 42) * 84 + p[2] - 42; }
inline const char *zone_name(char c) {
  switch (c) {
    case 'E': return "America/New_York";
    case 'C': return "America/Chicago";
    case 'M': return "America/Denver";
    case 'Z': return "America/Phoenix";
    case 'P': return "America/Los_Angeles";
    case 'A': return "America/Anchorage";
    case 'D': return "America/Adak";
    case 'H': return "Pacific/Honolulu";
    case 'R': return "America/Puerto_Rico";
    default: return "Pacific/Guam";
  }
}

// Up to five towns, best first: for a ZIP code the town it belongs to and those that share it, for a name the biggest
// ones called that, and only without any of those the ones that start with it. "Salem", "Salem OR" and "Salem, Oregon" all work.
inline std::vector<Town> find_towns(const std::string &typed) {
  std::vector<Town> exact, starts;
  std::string text = plain(typed.c_str(), typed.size());
  int zip = 0;
  // "12345" or "12345-6789"
  bool by_zip = text.size() >= 5 && (text.size() == 5 || text[5] == ' ');
  for (int i = 0; by_zip && i < 5; i++) { by_zip = isdigit((unsigned char) text[i]); zip = zip * 10 + text[i] - '0'; }
  const char *state = "", *full = "";
  std::string in_state;      // what was typed, less this state's name at the end
  for (const char *p = PLACES + 1; *p;) {
    const char *end = strchr(p, '\n');
    if (*p == '#') {
      state = p + 1; full = "";
      for (auto &s : STATES) if (strncmp(s[0], state, 2) == 0) full = s[1];
      in_state.clear();
      for (std::string tail : {plain(state, 2), plain(full, strlen(full))})
        if (!tail.empty() && text.size() > tail.size() + 1 && text.compare(text.size() - tail.size() - 1, std::string::npos, " " + tail) == 0)
          in_state = text.substr(0, text.size() - tail.size() - 1);
      p = end + 1;
      continue;
    }
    const char *eq = (const char *) memchr(p, '=', end - p), *zips = eq + 8, *shared = (const char *) memchr(zips, '!', end - zips);
    int own = ((shared ? shared : end) - zips) / 3, size = -1;
    bool whole = true;
    if (by_zip) {
      for (int i = 0; i < own; i++) if (three(zips + i * 3) == zip) size = 1000 + own;
      if (shared) for (const char *z = shared + 1; z < end; z += 3) if (three(z) == zip) size = own;
    } else if (tolower((unsigned char) *p) == text[0] || text[0] == 's' || text[0] == 'm' || text[0] == 'f') {
      std::string name = plain(p, eq - p);
      // A state at the end narrows it down, but a town may really be called that ("Kansas City", "New York").
      if (name == text) size = own;
      else if (!in_state.empty() && name == in_state) size = 1000 + own;
      else if (text.size() >= 3 && name.compare(0, text.size(), text) == 0) { size = own; whole = false; }
      else if (in_state.size() >= 3 && name.compare(0, in_state.size(), in_state) == 0) { size = 1000 + own; whole = false; }
    }
    if (size >= 0) (whole ? exact : starts).push_back({std::string(p, eq - p) + ", " + full, three(eq + 2) / 100.0f - 90, three(eq + 5) / 100.0f - 180, zone_name(eq[1]), size});
    p = end + 1;
  }
  auto &out = exact.empty() ? starts : exact;
  std::stable_sort(out.begin(), out.end(), [](const Town &a, const Town &b) { return a.size > b.size; });
  // Named with its state: only that state's.
  if (!by_zip && !out.empty() && out[0].size >= 1000) while (out.back().size < 1000) out.pop_back();
  // "Mt Pleasant" beside "Mount Pleasant" is the same place.
  for (size_t i = 1; i < out.size() && i < 6;) {
    bool twice = false;
    for (size_t j = 0; j < i; j++) twice |= plain(out[i].label.c_str(), out[i].label.size()) == plain(out[j].label.c_str(), out[j].label.size());
    if (twice) out.erase(out.begin() + i); else i++;
  }
  if (out.size() > 5) out.resize(5);
  return out;
}

}  // namespace fam
