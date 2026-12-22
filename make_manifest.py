"""Copies a clock's program into the updates folder and writes the manifest the clock reads.

python make_manifest.py <clock id> <firmware.ota.bin> <version> <output folder>
"""
import hashlib
import json
import pathlib
import sys

clock, program, version, out = sys.argv[1:]
data = pathlib.Path(program).read_bytes()
if version.encode() not in data:
    sys.exit(f"{program} is not version {version}")
out = pathlib.Path(out)
out.mkdir(parents=True, exist_ok=True)
# The version is in the name, so a clock never pairs a new manifest with an old program still in a cache.
name = f"{clock}-{version}.bin"
(out / name).write_bytes(data)
manifest = {
    "name": "Family clock",
    "version": version,
    "builds": [{
        "chipFamily": "ESP32-S3",
        "ota": {"path": name, "md5": hashlib.md5(data).hexdigest()},
    }],
}
(out / f"{clock}.manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
