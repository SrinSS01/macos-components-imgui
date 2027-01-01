#!/usr/bin/env python3
"""Build the portable identifier index from the reference Mac. Never export icon images."""
import argparse
import collections
import json
from pathlib import Path
import plistlib
import re
import subprocess
import tempfile
import unicodedata

ROOT = Path(__file__).resolve().parents[2]
GLYPHS = Path('/System/Library/PrivateFrameworks/SFSymbols.framework/Resources/CoreGlyphs.bundle/Contents/Resources')
TYPES = Path('/System/Library/CoreServices/CoreTypes.bundle/Contents/Resources')
OUT = ROOT / 'reference/icons'
HOST = ROOT / 'apps/showcase'


def run(*args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()


def appkit(directory):
    sdk = Path(run('xcrun', '--show-sdk-path'))
    headers = sdk / 'System/Library/Frameworks/AppKit.framework/Headers'
    constants = sorted({key for f in headers.glob('*.h') for key in re.findall(
        r'APPKIT_EXTERN\s+NSImageName\s+const\s+(NSImageName\w+)', f.read_text())})
    # The string is not necessarily the constant with "ImageName" removed.
    code = ['#import <AppKit/AppKit.h>', 'int main() { @autoreleasepool {']
    code += [f'printf("{key}\\t%s\\n", [{key} UTF8String]);' for key in constants]
    src = directory/'names.mm'
    src.write_text('\n'.join([*code, '}}']))
    exe = directory/'names'
    run('clang++', '-framework', 'AppKit', '-Wno-deprecated-declarations', src, '-o', exe)
    return dict(line.split('\t') for line in run(exe).splitlines())


def characters():
    sdk = Path(run('xcrun', '--show-sdk-path'))
    events = sdk/'System/Library/Frameworks/Carbon.framework/Frameworks/HIToolbox.framework/Headers/Events.h'
    for name, code in re.findall(r'(k\w+Unicode)\s*=\s*(0x[0-9A-Fa-f]+)', events.read_text()):
        yield name, chr(int(code, 16))
    # Literal glyphs in the player and comparison view beyond Events.h.
    for char in '←→…':
        assert char in (HOST/'player.cpp').read_text()
        yield unicodedata.name(char).title(), char


def music(root):
    base = root/'src/ui/components/music_icons'
    header = base.with_suffix('.hpp').read_text().split('enum class IconGlyph')[1].split('Count,')[0]
    enum = set(re.findall(r'^  (\w+)(?: = 0)?,', header, re.M))
    rows = re.findall(r'\{IconGlyph::(\w+), "([^"]+)", (\d+), ([.0-9]+f), SymbolWeight::(\w+)\}',
                      base.with_suffix('.cpp').read_text())
    assert {row[0] for row in rows} == enum and len(rows) == len(enum), 'Unindexed Music Craft glyph'
    return rows


def gather(directory, music_root):
    def load(name):
        return plistlib.loads((GLYPHS/name).read_bytes())
    order = load('symbol_order.plist')
    aliases = load('name_aliases.strings')
    reverse = collections.defaultdict(list)
    for old, current in sorted(aliases.items()):
        reverse[current].append(old)
    avail = load('name_availability.plist')
    assert not set(avail['symbols']) - set(order) - aliases.keys()
    assert set(aliases.values()) <= set(order) and len(order) == len(set(order))
    categories = load('symbol_categories.plist')
    search = load('symbol_search.plist')
    restrictions = load('symbol_restrictions.strings')
    rows = []
    for name in order:
        release = avail['year_to_release'][avail['symbols'][name]]['macOS']
        rows.append(('sf', name, '', release, '|'.join(categories.get(name, [])),
                     '|'.join(reverse[name]), ' '.join(search.get(name, [])), int(name in restrictions)))
    for name, key in appkit(directory).items():
        rows.append(('appkit', name, key, '', 'Touch Bar' if 'TouchBar' in name else '', '', '', 0))
    for file in sorted(TYPES.glob('*.icns')):
        rows.append(('type', file.name, '', '', '', '', '', 0))
    apps = Path('/System/Applications')
    paths = [*apps.glob('*.app'), *(apps/'Utilities').glob('*.app'),
             *Path('/System/Library/CoreServices').glob('*.app'),
             *Path('/System/Library/CoreServices/Applications').glob('*.app'),
             Path('/Applications/Safari.app')]
    for path in sorted(set(paths)):
        info = path/'Contents/Info.plist'
        if info.exists():
            bundle = plistlib.loads(info.read_bytes())['CFBundleIdentifier']
            rows.append(('app', path.stem, bundle, '', '', '', str(path), 0))
    for name, char in characters():
        rows.append(('char', name, char, '', '', '', f'U+{ord(char):04X}', int(ord(char) >= 0xE000)))
    specs = music(music_root)
    assert all(aliases.get(row[1], row[1]) in order for row in specs)
    identifiers = set(order) | aliases.keys() | {row[1] for row in rows if row[0] == 'char'}
    for name, base in [('showcase', ROOT), ('music_custom', music_root)]:
        for line in (ROOT/f'tools/icons/{name}.tsv').read_text().splitlines()[1:]:
            path, label, *symbol = line.split('\t')
            assert (base/path).is_file(), path
            assert not symbol or symbol[0] in identifiers, label
    return rows, aliases, specs


def table(header, rows):
    lines = ['\t'.join(map(str, r)) for r in rows]
    assert all(len(r.split('\t')) == len(header.split()) and '\n' not in r for r in lines)
    return '\t'.join(header.split()) + '\n' + '\n'.join(lines) + '\n'


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--music', type=Path, default=ROOT.parent/'music-craft')
    cli.add_argument('--check', action='store_true')
    args = cli.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        directory = Path(tmp)
        rows, aliases, specs = gather(directory, args.music)
        exe = directory/'probe'
        run('clang++', '-std=c++20', '-O2', '-fobjc-arc', '-framework', 'AppKit', '-framework', 'CoreText',
            '-I', ROOT/'tools/icons', ROOT/'tools/icons/icons_macos.mm', ROOT/'tools/icons/probe.mm', '-o', exe)
        samples = [(r[0], r[6] if r[0] == 'app' else r[2] or r[1]) for r in rows] + [('sf', old) for old in sorted(aliases)]
        misses = run(exe, input=''.join(f'{source}\t{key}\n' for source,key in samples)).splitlines()
    report = dict(macos=run('sw_vers','-productVersion'), build=run('sw_vers','-buildVersion'),
                  sdk=run('xcrun','--show-sdk-version'), counts=dict(collections.Counter(r[0] for r in rows)),
                  aliases=len(aliases), music_craft=len(specs), probed=len(samples), sizes=[32,94], unavailable=misses)
    print(report)
    results = {'catalog.tsv':table('source name key macOS categories aliases keywords restricted',rows),
               'music.tsv':table('glyph symbol points scale weight',specs),
               'audit.json':json.dumps(report,indent=2)+'\n'}
    OUT.mkdir(parents=True, exist_ok=True)
    for filename, data in results.items():
        path = OUT/filename
        if args.check:
            if path.read_text() != data:
                raise SystemExit(f'Index drift in {filename}')
        else:
            path.write_text(data)


if __name__ == '__main__':
    main()
