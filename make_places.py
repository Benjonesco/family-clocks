"""Writes common/places.h, the clock's own list of US towns and ZIP codes, from the `zipcodes` package on PyPI.

    pip install zipcodes && python make_places.py > common/places.h
"""
import re
from collections import defaultdict
import zipcodes

ZONES = {"America/New_York": "E", "America/Detroit": "E", "America/Kentucky/Louisville": "E", "America/Kentucky/Monticello": "E",
         "America/Indiana/Indianapolis": "E", "America/Indiana/Vincennes": "E", "America/Indiana/Marengo": "E", "America/Indiana/Petersburg": "E",
         "America/Indiana/Winamac": "E", "America/Indiana/Vevay": "E", "America/Chicago": "C", "America/Menominee": "C", "America/Indiana/Tell_City": "C",
         "America/Indiana/Knox": "C", "America/North_Dakota/New_Salem": "C", "America/North_Dakota/Beulah": "C", "America/North_Dakota/Center": "C",
         "America/Denver": "M", "America/Boise": "M", "America/Phoenix": "Z", "America/Los_Angeles": "P", "America/Anchorage": "A", "America/Nome": "A",
         "America/Juneau": "A", "America/Sitka": "A", "America/Yakutat": "A", "America/Metlakatla": "A", "Napakiak": "A", "America/Adak": "D",
         "Pacific/Honolulu": "H", "America/Puerto_Rico": "R", "America/St_Thomas": "R", "Pacific/Guam": "G", "Pacific/Saipan": "G"}


def code(n: int) -> str:
    """0 to 592703 as three characters, * to }."""
    return "".join(chr(42 + n // 84 ** i % 84) for i in (2, 1, 0))


places = defaultdict(lambda: {"own": [], "also": [], "at": [], "zone": ""})
for z in zipcodes.list_all():
    if not z["active"] or not z["lat"] or not float(z["lat"]) or z["timezone"] not in ZONES or z["state"] in ("AA", "AE", "AP"):
        continue
    for i, city in enumerate([z["city"], *z["acceptable_cities"]]):
        if not re.fullmatch(r"[A-Za-z0-9 .'/&-]+", city):
            continue
        p = places[z["state"], city]
        p["also" if i else "own"].append(int(z["zip_code"]))
        p["at"].append((float(z["lat"]), float(z["long"])))
        p["zone"] = p["zone"] or ZONES[z["timezone"]]
print("""// US towns and ZIP codes, so the weather town can be found without asking anyone. Written by make_places.py: don't edit.
// Town names from the `zipcodes` package (MIT); positions from GeoNames (geonames.org, CC BY 4.0).
// Each line: town = time zone, latitude + 90 and longitude + 180 in hundredths, its own ZIP codes, then ! and the ZIP codes
// it shares. Numbers are three characters each, base 84 from '*'. A line with # starts a state.
#pragma once
namespace fam {
inline constexpr char PLACES[] = R"~(""")
state = ""
for (st, city), p in sorted(places.items()):
    if st != state:
        state = st
        print("#" + st)
    lat, lon = (sum(v[i] for v in p["at"]) / len(p["at"]) for i in (0, 1))
    line = city + "=" + p["zone"] + code(round((lat + 90) * 100)) + code(round((lon + 180) * 100))
    print(line + "".join(map(code, sorted(p["own"]))) + ("!" + "".join(map(code, sorted(p["also"]))) if p["also"] else ""))
print(""")~";
}  // namespace fam""")
