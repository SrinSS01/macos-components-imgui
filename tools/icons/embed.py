"""Embed the checked-in Forma faces, checking the imported files before compilation."""

import argparse
import hashlib
from pathlib import Path

FONTS = Path(__file__).resolve().parents[2] / "src/icons/forma"
WEIGHTS = ("Light", "Regular", "Medium", "Semibold", "Bold")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--embed", action="store_true")
    args = parser.parse_args()
    contents = {}
    for line in (FONTS / "SHA256SUMS").read_text(encoding="ascii").splitlines():
        digest, name = line.split()
        data = (FONTS / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"Forma asset differs from imported version: {name}")
        contents[name] = data

    offsets = [0]
    data = bytearray()
    for weight in WEIGHTS:
        data.extend(contents[f"FormaSymbols-{weight}.ttf"])
        offsets.append(len(data))

    binary = args.output.with_suffix(".bin")
    binary.write_bytes(data)
    with args.output.with_suffix(".tmp").open("w", encoding="ascii") as out:
        out.write("static constexpr size_t offsets[] = {" + ",".join(map(str, offsets)) + "};\n")
        if args.embed:
            out.write('static constexpr unsigned char fontData[] = {\n')
            out.write(f'#embed "{binary.name}"\n}};\n')
        else:
            # MSVC limits the size of concatenated literals. Use independent
            # rows and skip the terminator on each row in the font reader.
            chunk = 2048
            literals = tuple(f"\\{b:03o}" for b in range(256))
            out.write(f'static const char fontChunks[][{chunk + 1}] = {{\n')
            for pos in range(0, len(data), chunk):
                out.write('"' + "".join(map(literals.__getitem__, data[pos:pos+chunk])) + '",\n')
            out.write("};\n")
    args.output.with_suffix(".tmp").replace(args.output)
    print(f"Embedded {len(WEIGHTS)} Forma Symbols fonts ({len(data)} bytes)")


if __name__ == "__main__":
    main()
