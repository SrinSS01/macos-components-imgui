# Icon catalogue

Open **Components → Icons** or run `./build-desktop/showcase --page Icons`. In a locally served browser build use [the Icons page](http://127.0.0.1:8765/?page=Icons). The index is embedded in the showcase. No sibling checkout or network access is needed to browse it.
![Forma Symbols catalogue with the glass preview open](icons.png)


## Forma Symbols

The desktop showcase, browser build and installed SDK use **Forma Symbols 2.0.0**. Each of the five embedded TrueType faces contains the same 8,533 icons. The first 799 names keep their original code points. The other 7,734 match the entire [formerly missing list](../reference/icons/name-only-sf-symbols.txt). The catalogue uses U+E000 through U+F8FF and then U+F0000 through U+F0854. Try `0.circle`, `textformat.characters.ml` or `U+F0854`.

All targets use FreeType and require no font installation. Text fonts are independent.

- Use the weight menu to switch between **Light**, **Regular**, **Medium**, **Semibold** and **Bold** in the grid and inspector. Select a category or search by name, alias, tag or code point. Try `share`, `home`, `speaker.wave.3.fill` or `U+E0CA`.
- Click a tile to open the glass inspector. **Copy C++** includes the selected weight. Double-click or press **⌘C** (**Ctrl+C** elsewhere) outside the search field for the primary copy action. **Done** or Escape closes the inspector.
- Search by project use to find the corresponding Forma icon. For example, `LyricsBubble` opens the result for `quote.bubble` and `Open Audio File shortcut` finds `command`. The inspector lists related uses without duplicating tiles. Searches with no match show an empty result.

## Using the SDK

Include [macui/icons.hpp](../include/macui/icons.hpp). The shared atlas belongs to the current ImGui context and is released on context shutdown. The default weight is Regular.

```cpp
#include <macui/icons.hpp>

void drawToolbar(MacUI::Context &ui) {
  auto &icons = MacUI::icons();
  icons.draw(ui, "house", ui.next(24, 24), ui.theme.ink());
  icons.draw(ui, "heart.fill", ui.next(24, 24), ui.theme.accent,
             MacUI::IconWeight::Semibold);
}
```

`MacUI::bundledIcons()` enumerates each canonical name once with its code point, category, style, aliases and search tags. `MacUI::bundledIcon("home")` resolves to `house`. Unknown keys return a null pointer. The showcase sidebar, window resize grip, Liquid Glass transport demo and video player use this same family. State-dependent geometry such as the traffic lights remains custom.

## Build and installation

The `macui` target embeds the five [checked-in TrueType faces](../src/icons/forma) and their metadata. The SDK exports this as `MacUI::macui`. The earlier in-tree `macui_reference` name remains an alias. CMake uses the same assets for the release and web workflows, including clean builds with no sibling directories.

```sh
cmake --preset desktop
cmake --build --preset desktop
ctest --preset desktop -R icon --output-on-failure
cmake --install build-desktop --prefix ./build-sdk
```

The [embedder](../tools/icons/embed.py) checks the [asset hashes](../src/icons/forma/SHA256SUMS) before compilation. Compilers with binary embedding support use `#embed`. The C++20 fallback reads fixed-size string chunks to avoid compiler limits on long literals. Both paths supply the original bytes to FreeType. Keep the [font notice](../src/icons/forma/NOTICE.txt) with the SDK.

## Rendering

The 2.0 fonts use a 6,000-unit em and a vertical center of 2,100 units. The renderer uses the horizontal advance and a minimum 32 pt frame at the 24 pt reference size. TrueType does not record the individual canvas heights. The [height table](../reference/icons/forma2-tall.tsv) preserves vertical padding for the 748 symbols where at least one weight is taller than the larger of 32 pt and its horizontal advance. A value of 32 means that the standard frame and horizontal advance suffice. Review these measurements when updating the typeface.

The [atlas](../src/icons/atlas.cpp) uses the ImGui 1.92 texture protocol. It allocates one 2048 × 2048 texture on first use, caches 550 thumbnail slots and nine large previews, and updates changed regions. Images referenced in this frame cannot be evicted. A separately constructed `IconAtlas` requires `release()` after the backend retires its GPU textures and before the context is destroyed. `draw` returns false for a missing name, failed rasterization, invalid destination or full pool.

## Reference inventory on macOS 26.5.2, build 25F84

The following counts describe an offline research snapshot. The showcase reads names from the active Forma catalogue. It does not add placeholder tiles from this snapshot.

The former **Name only** entries are available as [7,734 SF Symbols names](../reference/icons/name-only-sf-symbols.txt) or [all 8,335 entries by source](../reference/icons/name-only-all.tsv). These lists reconstruct the old grid from the saved inventory and Forma 1.0.0 lookup, including aliases and redirects. The grid checked SF Symbols and characters for artwork. It always showed AppKit, file type and application entries as names. Aliases and project uses did not have separate tiles.

| Source | Entries | How the list is bounded |
| --- | ---: | --- |
| SF Symbols | 8,302 | Every canonical name in the installed CoreGlyphs symbol order, including localized variants. The snapshot records 970 alternate names. |
| AppKit | 139 | All NSImageName constants found in the AppKit headers of SDK 26.5, including Touch Bar identifiers. The generator compiles a small program to resolve the constant values. |
| File types | 259 | All top-level `.icns` filenames in CoreTypes.bundle/Contents/Resources. |
| Applications | 194 | Top-level bundles in /System/Applications, its Utilities folder, /System/Library/CoreServices and its Applications folder, plus /Applications/Safari.app. Separate bundles can have the same display name. |
| Characters | 13 | Ten Unicode constants in HIToolbox Events.h and three additional characters used by the showcase player. Private-use characters are indexed by name and code point. |
| **System total** | **8,907** | The unit of coverage is an identifier or application bundle. Different identifiers can share artwork. |

[Showcase inventory](../tools/icons/showcase.tsv) covers 110 uses across 16 files. Six are literal text glyphs. Motion and the resize grip use project labels without assigned system identifiers. All 154 uses across both projects have a Forma preview. The catalogue does not certify that an application renders those exact glyphs.

Music Craft has 36 exact IconGlyph mappings and [eight additional uses](../tools/icons/music_custom.tsv) covering window controls, equalizer bars and menu characters. Every enum member must resolve exactly once during generation. The two use lists are separate from the system total. Changes to handwritten paths need a new source review. The index cannot establish which private assets, third-party artwork, fonts, or dynamically generated images every Mac app may use.

## Verification

The [reference-only probe](../tools/icons/icons_macos.mm) uses AppKit, NSWorkspace and CoreText on the reference Mac. Neither the showcase nor the SDK uses these APIs to load icons. Both use FreeType for the embedded fonts.

The [audit](../reference/icons/audit.json) records a nonzero-alpha check for each system entry and alias at both 32 and 94 pixels. This tests lookup and rasterization. It does not establish pixel equivalence, uniqueness of application icons returned by NSWorkspace, or permission to reuse a design. Restriction flags are advisory. Review Apple's [SF Symbols resources and terms](https://developer.apple.com/sf-symbols/) for your intended use.

To verify the snapshot on the reference Mac with Xcode command line tools and Music Craft next to this checkout, run the following from the repository root.

```sh
python3 tools/icons/index.py --check --music ../music-craft
cmake --build --preset desktop
ctest --preset desktop -R icon --output-on-failure
```

Omit `--check` to regenerate. The generator reads local name, alias, category, keyword, restriction and availability metadata without calling private framework code. This metadata layout is version-specific. Review the generated diff, project mappings and test counts when changing the reference build. Ordinary builds consume only the project use tables and Forma metadata without probing the build host. The [browser clipboard test](../tests/web/icons.cjs) uses Playwright Chromium against the site served on port 8765.

## Refreshing the embedded family

Maintainers can audit the embedded family against the original Forma 2.0 export with the following command.

```sh
python3 tools/icons/forma.py "../SF Recreate" --check
```

Omit `--check` to import the five TTFs and metadata. Review changes to the catalogue, frame heights, font notice and redistribution permissions before releasing an updated family. Ordinary SDK consumers do not need the importer.

To run the [WebGPU clipboard check](../tests/web/icons.cjs), serve the web build on port 8765. The test covers supplementary Unicode lookup, weight selection and copying C++ calls.
