# Video player

[Showcase](video-tv.png) · [Wide desktop overlay](video-tv-wide.png) · [Dragging the timeline](video-tv-held.png) · [Full screen](video-tv-full.png) · [Subtitles menu](video-tv-subtitles.png) · [Audio menu](video-tv-audio.png) · [SDK](../include/macui/player.hpp)

The showcase and SDK now open with the desktop **Cinema** overlay. Its controls follow the supplied Apple TV screenshots and the [Mac playback guide](https://support.apple.com/guide/tvapp-mac/atv31d6caa7/mac). The showcase uses its own movie and metadata. The two corner groups, three central buttons and lower options group each sample the frame beneath them. The slim seek bar and time labels sit directly over the movie.

- The red window button closes and pauses, yellow switches to the in-page mini-player, and green expands. The diagonal arrows beside Share toggle full screen. F and Escape also work. Move the pointer to the upper left to reveal window controls in full screen.
- Picture in Picture keeps the same clock in a smaller frame. Share opens local copy actions for title and playback time. It does not invoke a system share sheet.
- Drag the upper-right slider to change volume or click the speaker to mute. Time and volume thumbs lift into the existing glass material during tracking.
- Click the center to play or pause. The circular arrows skip 10 seconds. Drag the lower rail to seek. The bottom-right buttons open subtitles and audio options. The silent demo offers English, French and Spanish captions. Local movies expose available audio and supported text subtitle tracks. Right-click the video for speed and looping.

The compact overlay is used for mini playback and frames below 384 × 300 points on either axis. It retains the earlier 464 × 260 reference's central 64-point play button, 48-point skip buttons, corner actions and floating timeline. Very small frames drop controls progressively. The SDK also supports the earlier WebKit layout via `PlayerStyle::Inline`. Set it explicitly if migrating an Inline host.

The desktop positions, icons, fade timing, glass response over moving content and popup behavior are reconstructions. Reduce Transparency uses solid controls and Reduce Motion snaps transitions. See [evidence N30–N31](evidence.md) for the limits of the reference.

## TV measurements

**Forma update.** The player now draws [Forma Symbols](icons.md) for transport and utility controls. The original full-window and hover comparisons below describe the earlier custom glyphs. The latest [hover measurement](../tests/visual/player/forma-hover/metrics.json) gives **0.86207 SSIM** and **5.26 RGB MAE** for the entire 81 × 36 px control group. The two 36 px hover targets still align. The full-window measurement needs the original private desktop capture to be repeated.

![Native subtitle hover, Forma rendering and absolute difference](../tests/visual/player/forma-hover/comparison.png)

### Earlier measurements

| Reference | Vulkan | Absolute difference | Heatmap |
|---|---|---|---|
| ![Original](../reference/measurements/player/tv/volume.png) | ![Rendered](../tests/visual/player/tv/volume-vulkan.png) | ![Absolute](../tests/visual/player/tv/absolute.png) | ![Heatmap](../tests/visual/player/tv/heatmap.png) |

The [report](../tests/visual/player/tv/metrics.json) covers the complete **106 × 58 supplied volume crop only**. The [fixture](../tests/visual/player/tv/tv.png) is 856 × 480 at 1× with a black backdrop. Its declared comparison origin is (673, 17). No image registration or scaling is performed. The same PNG informed the fit, so this is a calibration check. SSIM is 0.998582, mean absolute channel error is 0.142 on a 0–255 scale and maximum edge deviation is 1 px. 189 of 6,148 pixels differ. The largest channel error is 36. Differences remain at the capsule edge, rail cap, thumb and shadow. The crop lacks confirmed build, display scale and color profile. The HEIC photograph was used only for layout review.

The separate 1920 × 1080 desktop PNG gives an 1851 × 1041 window at (65, 30). The [previous render](../tests/visual/player/tv-window/before/before.png) and [current render](video-tv-wide.png) use this window size. The [whole-window difference](../tests/visual/player/tv-window/current/absolute.png) includes the extra full-screen button. The large black background raises whole-window SSIM. Maximum edge deviation remains 42 px and 9,220 pixels differ.

| SSIM | [Previous](../tests/visual/player/tv-window/before/metrics.json) | [Pre-Forma](../tests/visual/player/tv-window/current/metrics.json) |
|---|---:|---:|
| Whole window | 0.98289 | 0.99792 |
| Play | 0.91337 | 0.99396 |
| Skip back / forward | 0.73591 / 0.73887 | 0.97786 / 0.97674 |
| Picture in Picture and Share | 0.76789 | 0.93714 |
| Volume panel | 0.89913 | 0.96535 |
| Subtitle and audio buttons | 0.78390 | 0.94313 |

Short audio and subtitle lists now leave a [five-point inset beneath the final row](video-tv-menu-inset.png), matching both sides. Longer lists retain their 25-point scroll footer. The two native menu captures retain their original color profiles. The comparator converts to sRGB and compares each full panel at fixed bounds, including the native pointer. This measures the panel contents and shape only. Window placement, scale, animation and other menu pages remain unverified.

| Native capture | Vulkan panel | Absolute difference | SSIM |
|---|---|---|---:|
| ![Subtitles](../reference/measurements/player/tv/subtitles.png) | ![Vulkan subtitles](../tests/visual/player/tv-menus/subtitles-panel.png) | ![Subtitle difference](../tests/visual/player/tv-menus/subtitles-absolute.png) | [0.95568](../tests/visual/player/tv-menus/subtitles.json) |
| ![Audio](../reference/measurements/player/tv/audio.png) | ![Vulkan audio](../tests/visual/player/tv-menus/audio-panel.png) | ![Audio difference](../tests/visual/player/tv-menus/audio-absolute.png) | [0.97142](../tests/visual/player/tv-menus/audio.json) |

**Validation pending.** Both menus miss the 0.99 SSIM target. The desktop PNG is kept private. Supply the original file for the window test.

```sh
./build/showcase --player-reference tv-wide --output build/tv-wide.png
.venv/bin/python tools/parameter-fitting/tv_panel.py
.venv/bin/python tests/visual/tv_volume.py build/showcase build/tv-comparison
.venv/bin/python tests/visual/tv_menus.py build/showcase build/tv-menus
.venv/bin/python tests/visual/tv_window.py build/tv-wide.png build/tv-window --desktop /path/to/source.png
```

### Grouped button hover

[Showcase preview](video-tv-hover.png) · [Original capture](../reference/measurements/player/tv/subtitles-hover.png) · [Report](../tests/visual/player/tv-hover/metrics.json)

The strip shows native Apple TV, the previous Vulkan rendering, the corrected rendering and absolute error from left to right.

![Subtitles hover comparison](../tests/visual/player/tv-hover/comparison.png)

The 81 × 36 px panel retains contiguous hit cells. Each highlight uses the center of its circular end cap. The measured subtitle hover improved from 0.73668 to 0.94499 SSIM. Mean absolute RGB error fell from 15.80 to 2.95 on the 0–255 scale. Stroke antialiasing and edge differences remain. Audio uses the same alignment rule, verified against the mirrored footprint only.

```sh
./build/showcase --page 14 --appearance dark --hover Subtitles --frames 26 --output build/hover.png
.venv/bin/python tests/visual/tv_hover.py build/showcase build/tv-hover --before tests/visual/player/tv-hover/before.png
```

## SDK example

Keep one `Player` per movie and a unique ID per overlay. Initialize the duration from your source. Call this inside a visible ImGui window after attaching the MacUI context. Supply the texture for the current frame, registered with your renderer. Use the normal [Vulkan glass callback](architecture.md) at attachment.

```cpp
#include <macui/player.hpp>

void drawMovie(MacUI::Context& ui, MacUI::Player& player, ImTextureID frame) {
    player.title = "Evening Passage";
    player.subtitle = "S1, E1 · The Crossing";
    if (player.closed) {
        if (ui.button("reopen", "Reopen player")) player.closed = false;
        return;
    }
    auto bounds = player.mini ? ui.next(320, 180) : ui.next(0, 320);
    ui.draw->AddImage(frame, bounds.min(), bounds.max());
    MacUI::videoControls(ui, "movie", bounds, player, true);
}
```

Before drawing, call `player.advance(ui.delta)` once when using the SDK clock. Alternatively, assign your decoder's media time to `position`. The overlay itself never advances time. Match the frame aspect ratio in your host or add letterboxing. The final argument enables playback shortcuts for one primary player. It defaults to false.

| Host contract | Action |
|---|---|
| `duration`, `position` | Use seconds. Supply a positive finite duration. Call `seek(seconds)` to clamp to the track. |
| `playing`, `scrubbing`, `rate`, `loop` | Update the decoder at the selected time. Pause audio while scrubbing. The SDK clock handles looping and end of stream. |
| `style` | Defaults to `PlayerStyle::Cinema`. Choose `PlayerStyle::Inline` for the WebKit layout. |
| `title`, `subtitle`, `titleFont` | Desktop title and smaller episode line. Supply an optional borrowed bold ImFont from the host atlas. |
| `trackProvider` | Attach a [provider](#track-provider) for menu snapshots, selection and optional timed captions. |
| Without a provider, `hasCaptions`, `captionsEnabled`, `caption` | Advertise a track, observe the menu selection and supply the current single-line cue or an empty string between cues. |
| `mini`, `closed` | Cinema sets these flags. The host positions the smaller frame and stops audio when closed. Reset `closed` to reopen. |
| `poster` | Set true on a new file to show the initial play button in Inline. |
| `muted`, `volume`, `showVolume` | Apply zero gain when muted. Otherwise use the normalized volume. Hide the group for silent sources. |
| `expanded`, `allowExpand` | React to changes in your host window or omit the control. |
| `remaining` | Show negative remaining time in Inline. Cinema always uses remaining time. |

Space toggles playback, the horizontal arrows skip 10 seconds in Cinema or 15 seconds in Inline, M toggles mute, F toggles full screen and Escape exits it. Text entry and open popups suppress player shortcuts. Keyboard navigation leaves activation to the focused control. Inline exposes volume, full screen and options within the picture. Its double chevron opens a viewport-constrained menu with 0.5×, 1×, 1.25×, 1.5× and 2× playback, looping and time display.

## Track provider

Attach a [TrackProvider](../include/macui/player_tracks.hpp) once per source. Both desktop menu buttons use the same object. The provider decides which options exist, which one is checked, and what a selection does. This minimal example accepts menus from the host and delegates to its media backend.

```cpp
#include <macui/player.hpp>
#include <functional>
#include <utility>

struct MyTracks final : MacUI::TrackProvider {
    using Kind = MacUI::TrackKind;
    MacUI::TrackMenu subtitles, audio;
    std::function<bool(Kind, std::string_view)> switchTrack;
    std::function<std::string(double)> readCue;

    MacUI::TrackMenu menu(Kind kind) const override {
        return kind == Kind::Audio ? audio : subtitles;
    }

    bool select(Kind kind, std::string_view id) override {
        if (!switchTrack || !switchTrack(kind, id)) return false;
        (kind == Kind::Audio ? audio : subtitles).selectedId = id;
        return true;
    }

    std::string captionAt(double seconds) override {
        return readCue ? readCue(seconds) : std::string{};
    }
};

void attachTracks(MacUI::Player& player, MacUI::TrackMenu subtitles,
                  MacUI::TrackMenu audio, decltype(MyTracks::switchTrack) select,
                  decltype(MyTracks::readCue) cue) {
    auto tracks = std::make_shared<MyTracks>();
    tracks->subtitles = std::move(subtitles);
    tracks->audio = std::move(audio);
    tracks->switchTrack = std::move(select);
    tracks->readCue = std::move(cue);
    player.trackProvider = tracks;
}
```

For example, a menu can be initialized as `MacUI::TrackMenu{"Audio", {{"main", "English"}, {"ad", "English AD", false}}, "main", "No audio"}`. Use nonempty stable IDs unique within each menu. Labels can repeat or change. The optional third field of a row controls whether it is enabled. Supply Auto, Off or other policies as ordinary rows if supported. An empty list produces a disabled message using the optional fourth menu field.

- `menu` returns a value snapshot each frame the popup is open. Publish updates on the drawing thread. Keep queries fast and avoid blocking I/O.
- `select` receives the menu kind and row ID. Copy the ID before queuing work. Return true to close the popup or false to keep it open on failure. The next snapshot controls the checkmark. An asynchronous host can wait for backend confirmation before changing `selectedId`.
- `captionAt` receives media time in seconds, including seeks. Return a single line, or an empty string for gaps, disabled subtitles or a host-rendered overlay. This override is optional.
- While attached, the provider takes precedence over the legacy fields. Call `player.trackProvider.reset()` to return to `audioTracks`, `subtitleTracks`, their indices and the caption flags. No FFmpeg dependency is required.

The [showcase providers](../apps/showcase/track_providers.hpp) implement a silent demo, local FFmpeg playback and a separate screenshot fixture. The [interaction test](../tests/interaction/player.cpp) exercises live reordering, disabled rows, a rejected switch, cue timing and detaching the provider.

## Showcase sources

The [animated landscape](../apps/showcase/player.cpp) uses only drawing primitives and media time. It is silent and demonstrates the volume control state. Local movies require pkg-config and installed FFmpeg development libraries. CMake checks libavformat 60+, libavcodec 60+, libavutil 58+, libswscale 7+ and libswresample 4+. Reconfigure after installing them. The SDK has no FFmpeg dependency. See the [dependency notes](dependencies.md).

```sh
./build/showcase --page 14
./build/showcase --video "/path/to/movie.mp4"
./build/showcase --page 14 --hold Timeline --frames 30 --output build/scrub.png
./build/showcase --player-reference tv-wide --click "Audio options" --frames 10 --output build/options.png
```

The [showcase adapter](../apps/showcase/movie.cpp) reads finite local files and converts SDR video to RGBA8 at up to 1280 × 720. Decode and seeks run synchronously and can stall on expensive streams. Audio uses a separate demux position and SDL output. Rate changes affect pitch. The [Vulkan uploader](../apps/showcase/video_texture.hpp) recycles mapped coherent buffers after the acquired image fence. A resolution change drains the queue before replacing the texture. An unchanged frame uses the previous image. Hiding the page or minimizing the host pauses playback. The adapter switches audio streams and reads embedded text cues. Auto uses the forced subtitle track when available. Only the latest cue is shown, with formatting removed. A ten-second seek preroll can miss long cues. Styled or bitmap subtitles, streaming, DRM, HDR, rotation metadata, AirPlay and system-wide picture-in-picture are outside this implementation.

## Inline WebKit calibration

The [probe](../reference/measurements/player/WebPlayer.swift) displays a local HTML video with WebKit's own controls and captures only its window. The [capture script](../reference/measurements/player/capture.sh) requires macOS, Swift, screen capture access and an FFmpeg CLI with libx264. Choose a new destination for each capture. Use the project's visual test environment to replay the archived images.

```sh
reference/measurements/player/capture.sh build/web-player
.venv/bin/python tests/visual/player.py build/showcase build/player-comparison
```

The original capture name `paused` denotes the initial poster, while `afterPause` follows playback. All three reports compare uncropped 856 × 480 sRGB rasters at 1×. The playing sample freezes its clock at the recorded timestamp. The large constant background makes whole-frame SSIM insensitive to small control differences.

| State | Native | Vulkan | Heatmap | SSIM | Changed pixels | Maximum edge deviation |
|---|---|---|---|---:|---:|---:|
| [Poster](../tests/visual/player/poster/metrics.json) | [PNG](../reference/measurements/player/webkit/856/paused.png) | [PNG](../tests/visual/player/poster/vulkan.png) | [PNG](../tests/visual/player/poster/heatmap.png) | 0.999821 | 445 | 1 px |
| [Paused](../tests/visual/player/paused/metrics.json) | [PNG](../reference/measurements/player/webkit/856/afterPause.png) | [PNG](../tests/visual/player/paused/vulkan.png) | [PNG](../tests/visual/player/paused/heatmap.png) | 0.998216 | 2,230 | 4 px |
| [Playing](../tests/visual/player/playing/metrics.json) | [PNG](../reference/measurements/player/webkit/856/playing.png) | [PNG](../tests/visual/player/playing/vulkan.png) | [PNG](../tests/visual/player/playing/heatmap.png) | 0.998079 | 2,246 | 4 px |

**Validation pending.** The candidate uses the measured AVKit color as a flat input. WebKit displays a decoded movie. The comparator flags this difference and the missing native text baseline, including a generic baseline warning for the textless poster. The shared controls miss the one-pixel maximum edge target. Median ΔE2000 is zero on these mostly uniform frames. Differences remain around the slider thumbs, icons and text. Native press timing, actual Safari and Apple TV shell behavior, 2× rendering and optical response over varied movies remain unverified. See [evidence N23–N25](evidence.md).
