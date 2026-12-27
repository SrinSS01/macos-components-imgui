#!/usr/bin/env python3
"""Stage only the public showcase inputs for Emscripten --preload-file DIR@/macui."""
import argparse
import json
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parents[2]
VISUAL = Path("tests/visual/current")
REPORT = VISUAL / "report"


def inputs():
    yield Path("reference/assets/coffee.png")
    yield Path("tests/visual/results/motion.json")
    summary = REPORT / "summary.json"
    yield summary
    cases = json.loads((ROOT / summary).read_text(encoding="utf-8"))["cases"]
    for name, metrics in cases.items():
        if "changed_pixels" not in metrics:
            continue
        key = Path(name)
        if not name or key.is_absolute() or ".." in key.parts:
            raise ValueError(f"Invalid comparison path {name!r}")
        yield Path("reference/screenshots") / (name + ".png")
        yield VISUAL / "vulkan" / (name + ".png")
        for filename in ("metrics.json", "heatmap.png", "overlay.png"):
            yield REPORT / key / filename


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Dedicated build directory for browser assets")
    target = parser.parse_args().output.resolve()
    files = set(inputs())
    # The entire staging directory is public. Reject symlinks and unrelated
    # files rather than including stale or local material in the deployment.
    for path in target.rglob("*"):
        if path.is_symlink() or (path.is_file() and path.relative_to(target) not in files):
            parser.error(f"Unexpected entry {path}, use a clean output directory")
    size = 0
    for relative in sorted(files):
        source = ROOT / relative
        if source.resolve() != source:
            parser.error(f"Expected regular asset at {source}")
        dest = target / relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dest)
        size += dest.stat().st_size
    print(f"Staged {len(files)} files ({size / 1024**2:.2f} MiB) in {target}")


if __name__ == "__main__":
    main()
