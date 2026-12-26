# Video player

[Showcase](video-tv.png) · [Wide desktop overlay](video-tv-wide.png) · [Dragging the timeline](video-tv-held.png) · [Audio menu](video-tv-audio.png) · [SDK](../include/macui/player.hpp)

The showcase and SDK now open with the desktop **Cinema** overlay. Its controls follow the supplied photo of Apple TV on Mac and the [Mac playback guide](https://support.apple.com/guide/tvapp-mac/atv31d6caa7/mac). The showcase uses its own movie and metadata. The two corner groups, three central buttons and lower options group each sample the frame beneath them. The slim seek bar and time labels sit directly over the movie.

- The red window button closes and pauses, yellow switches to the in-page mini-player, and green expands. Press Escape to exit full screen. Move the pointer to the upper left to reveal window controls in full screen.
- Picture in Picture keeps the same clock in a smaller frame. Share opens local copy actions for title and playback time. It does not invoke a system share sheet.
- Drag the upper-right slider to change volume or click the speaker to mute. Time and volume thumbs lift into the existing glass material during tracking.
- Click the center to play or pause. The circular arrows skip 10 seconds. Drag the lower rail to seek. The bottom-right buttons open subtitles and audio options. The demo has timed descriptive captions. Audio options expose mute, playback speed and looping. The local file adapter does not enumerate subtitle or alternate audio tracks.

The compact overlay is used for mini playback and frames below 384 × 300 points on either axis. It retains the earlier 464 × 260 reference's central 64-point play button, 48-point skip buttons, corner actions and floating timeline. Very small frames drop controls progressively. The SDK also supports the earlier WebKit layout via `PlayerStyle::Inline`. Set it explicitly if migrating an Inline host.

The desktop positions, icons, fade timing, glass response over moving content and popup behavior are reconstructions. Reduce Transparency uses solid controls and Reduce Motion snaps transitions. See [evidence N30](evidence.md) for the limits of the reference.

## TV measurements

| Reference | Vulkan | Absolute difference | Heatmap |
|---|---|---|---|
| ![Original](../reference/measurements/player/tv/volume.png) | ![Rendered](../tests/visual/player/tv/volume-vulkan.png) | ![Absolute](../tests/visual/player/tv/absolute.png) | ![Heatmap](../tests/visual/player/tv/heatmap.png) |

The [report](../tests/visual/player/tv/metrics.json) covers the complete **106 × 58 supplied volume crop only**. The [fixture](../tests/visual/player/tv/tv.png) is 856 × 480 at 1× with a black backdrop. Its declared comparison origin is (672, 17). No image registration or scaling is performed. The same PNG informed the fit, so this is a calibration check. SSIM is 0.998582, mean absolute channel error is 0.142 on a 0–255 scale and maximum edge deviation is 1 px. 189 of 6,148 pixels differ. The largest channel error is 36. Differences remain at the capsule edge, rail cap, thumb and shadow. The crop lacks confirmed build, display scale and color profile. The full-window HEIC is an angled photograph with glare, suitable for layout review only. Overall validation remains pending.

```sh
./build/showcase --player-reference tv-wide --output build/tv-wide.png
.venv/bin/python tools/parameter-fitting/tv_panel.py
.venv/bin/python tests/visual/tv_volume.py build/showcase build/tv-comparison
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
| `hasCaptions`, `captionsEnabled`, `caption` | Advertise a track, observe the menu selection and supply the current single-line cue or an empty string between cues. |
| `mini`, `closed` | Cinema sets these flags. The host positions the smaller frame and stops audio when closed. Reset `closed` to reopen. |
| `poster` | Set true on a new file to show the initial play button in Inline. |
| `muted`, `volume`, `showVolume` | Apply zero gain when muted. Otherwise use the normalized volume. Hide the group for silent sources. |
| `expanded`, `allowExpand` | React to changes in your host window or omit the control. |
| `remaining` | Show negative remaining time in Inline. Cinema always uses remaining time. |

Space toggles playback, the horizontal arrows skip 10 seconds in Cinema or 15 seconds in Inline, M toggles mute, F toggles full screen and Escape exits it. Text entry and open popups suppress player shortcuts. Keyboard navigation leaves activation to the focused control. Inline exposes volume, full screen and options within the picture. Its double chevron opens a viewport-constrained menu with 0.5×, 1×, 1.25×, 1.5× and 2× playback, looping and time display.

## Showcase sources

The [animated landscape](../apps/showcase/player.cpp) uses only drawing primitives and media time. It is silent and demonstrates the volume control state. Local movies require pkg-config and installed FFmpeg development libraries. CMake checks libavformat 60+, libavcodec 60+, libavutil 58+, libswscale 7+ and libswresample 4+. Reconfigure after installing them. The SDK has no FFmpeg dependency. See the [dependency notes](dependencies.md).

```sh
./build/showcase --page 14
./build/showcase --video "/path/to/movie.mp4"
./build/showcase --page 14 --hold Timeline --frames 30 --output build/scrub.png
./build/showcase --page 14 --click "Audio options" --frames 10 --output build/options.png
```

The [showcase adapter](../apps/showcase/movie.cpp) reads finite local files and converts SDR video to RGBA8 at up to 1280 × 720. Decode and seeks run synchronously and can stall on expensive streams. Audio uses a separate demux position and SDL output. Rate changes affect pitch. The [Vulkan uploader](../apps/showcase/video_texture.hpp) recycles mapped coherent buffers after the acquired image fence. A resolution change drains the queue before replacing the texture. An unchanged frame uses the previous image. Hiding the page or minimizing the host pauses playback. Streaming, DRM, HDR, embedded subtitle decoding, rotation metadata, AirPlay and system-wide picture-in-picture are outside this implementation.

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
