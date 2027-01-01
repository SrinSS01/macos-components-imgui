"""Import the five Forma TrueType faces and metadata from a supplied SF Recreate build."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re

OUTPUT = Path(__file__).resolve().parents[2] / "src/icons/forma"
WEIGHTS = ["Light", "Regular", "Medium", "Semibold", "Bold"]


def read_catalog(dist):
    catalog = json.loads((dist / "sdk/catalog.json").read_text(encoding="utf-8"))
    symbols = catalog["symbols"]
    version, upm, count = "2.0.0", 6000, 8533
    if (catalog["family"] != "Forma Symbols" or catalog["version"] != version
            or list(catalog["weights"]) != WEIGHTS or catalog["upm"] != upm
            or catalog["count"] != len(symbols) or len(symbols) != count):
        raise ValueError(f"Expected the matching Forma Symbols {version} font catalogue")
    if (OUTPUT / "index.inc").exists():
        original = re.findall(r'^\{"([^"]+)"', (OUTPUT / "index.inc").read_text(), re.M)
        if original != [s["name"] for s in symbols[:len(original)]]:
            raise ValueError("Review changes to existing Forma code points before importing")
    return symbols


def frame_heights(symbols):
    # TrueType provides horizontal advances but no per-glyph canvas heights.
    # The reference measurements only cover icons taller than the standard cell.
    path = OUTPUT.parents[2] / "reference/icons/forma2-tall.tsv"
    heights = {}
    with path.open(encoding="utf-8") as source:
        rows = csv.reader(source, delimiter="\t")
        if next(rows) != ["name", *WEIGHTS]:
            raise ValueError("Unexpected Forma metric columns")
        for name, *values in rows:
            if (name in heights or len(values) != len(WEIGHTS)
                    or not all(32 <= int(v) <= 255 for v in values)):
                raise ValueError(f"Invalid frame heights for {name}")
            heights[name] = values
    result = []
    for symbol in symbols:
        row = heights.pop(symbol["name"], ["32"] * len(WEIGHTS))
        result.append("{" + ",".join(row) + "},")
    if heights:
        raise ValueError(f"Unmatched frame heights: {list(heights)}")
    return "static constexpr unsigned char frameHeight[][5] = {\n" + "\n".join(result) + "\n};\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    dist = args.project / "dist"
    symbols = read_catalog(dist)
    names = set()
    rows = ["// Generated from Forma Symbols 2.0.0 by tools/icons/forma.py"]
    for i, symbol in enumerate(symbols):
        code = symbol["codepoint"]
        if code != (0xE000 + i if i < 0x1900 else 0xF0000 + i - 0x1900):
            raise ValueError(f"Unexpected character map at {i}")
        for key in [symbol["name"], *symbol["aliases"]]:
            if key in names or not re.fullmatch(r"[A-Za-z0-9._-]+", key):
                raise ValueError(f"Invalid or duplicate name {key!r}")
            names.add(key)
        meta = [symbol["category"], symbol["variant"], "|".join(symbol["aliases"]),
                " ".join(symbol["tags"])]
        fields = [json.dumps(symbol["name"]), hex(code), *map(json.dumps, meta)]
        rows.append("{" + ", ".join(fields) + "},")
    files = {"index.inc": ("\n".join(rows) + "\n").encode()}
    for weight in WEIGHTS:
        path = dist / "fonts/ttf" / f"FormaSymbols-{weight}.ttf"
        data = path.read_bytes()
        if not data.startswith(b"\x00\x01\x00\x00"):
            raise ValueError(f"Expected a TrueType font in {path}")
        files[path.name] = data
    files["heights.inc"] = frame_heights(symbols).encode("ascii")
    # Canonical system names can change while Forma retains an earlier name.
    system = OUTPUT.parents[2] / "reference/icons/catalog.tsv"
    redirects = ["// Canonical names linked through the indexed macOS aliases."]
    with system.open(encoding="utf-8") as source:
        for entry in csv.DictReader(source, delimiter="\t"):
            if entry["source"] != "sf" or entry["name"] in names:
                continue
            for alias in entry["aliases"].split("|"):
                if alias in names:
                    redirects.append("{" + json.dumps(entry["name"]) + ", " + json.dumps(alias) + "},")
                    break
    files["redirects.inc"] = ("\n".join(redirects) + "\n").encode()
    files["SHA256SUMS"] = "".join(
        f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in files.items()
    ).encode()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, data in files.items():
        if args.check:
            if (OUTPUT / name).read_bytes() != data:
                raise ValueError(f"Content mismatch for {name}")
        else:
            (OUTPUT / name).write_bytes(data)
    print(f"{len(symbols)} symbols, {len(names) - len(symbols)} aliases, {len(WEIGHTS)} weights")


if __name__ == "__main__":
    main()
