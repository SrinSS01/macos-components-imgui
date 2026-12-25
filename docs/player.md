# Video player

[Cinema showcase](video-cinema.png) · [Cinema timeline](video-cinema-held.png) · [Inline showcase](video-player.png) · [Glass scrubber](video-scrub.png) · [Playback menu](video-options.png) · [Public API](../include/macui/player.hpp)

The showcase opens on **Cinema**. The segmented control below the picture switches to **Inline** without restarting the movie. The SDK defaults to Inline for compatibility.

Cinema follows the supplied still. Relative to its approximately 464 × 260 raster, the central 64-pixel play control sits between 48-pixel ten-second skip buttons with centers 76 pixels apart. The close and mini-player buttons and the timeline are about 34 pixels tall. At the reference size, the timeline rail is 347 pixels wide. It shows elapsed and remaining time and exposes the thumb for interaction. On smaller frames, corner actions and skips give way to the main controls. The showcase mini-player keeps the same media clock in the lower right of the page. Closing pauses the movie and preserves the playhead for reopening.

These are estimates from the user's screenshot at an assumed 1× scale. The source app, build, physical scale, glass parameters and interaction timing are unverified. The native WebKit scores below apply only to Inline.

Inline targets the WebKit video player on macOS 26.5.2 (25F84). Opening a local movie starts on the poster with the centered play button. The upper-left control expands the player. The upper-right group contains the volume slider and mute control when audio is available. The lower group contains 15-second skips, playback, time labels, seeking and playback options. Narrow frames progressively remove controls.

Each glass group samples the video below it. Hovering or pressing a button introduces its own lens. Grabbing either thumb lifts the glass over the live rail. Reduce Transparency and hosts without a glass callback get solid controls. Reduce Motion snaps the transitions. The three-second idle delay, interaction feedback and menu choices are provisional.

## SDK example

Keep one `Player` per movie and a unique ID per overlay. Initialize the duration from your source. Call this inside a visible ImGui window after attaching the MacUI context. Supply the texture for the current frame, registered with your renderer. Use the normal [Vulkan glass callback](architecture.md) at attachment.

```cpp
#include <macui/player.hpp>

void drawMovie(MacUI::Context& ui, MacUI::Player& player, ImTextureID frame) {
    player.style = MacUI::PlayerStyle::Cinema;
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
| `style` | Choose `PlayerStyle::Inline` or `PlayerStyle::Cinema`. |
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
./build/showcase --page 14 --click "Inline" --click "Playback options" --frames 10 --output build/options.png
```

The [showcase adapter](../apps/showcase/movie.cpp) reads finite local files and converts SDR video to RGBA8 at up to 1280 × 720. Decode and seeks run synchronously and can stall on expensive streams. Audio uses a separate demux position and SDL output. Rate changes affect pitch. The [Vulkan uploader](../apps/showcase/video_texture.hpp) recycles mapped coherent buffers after the acquired image fence. A resolution change drains the queue before replacing the texture. An unchanged frame uses the previous image. Hiding the page or minimizing the host pauses playback. Streaming, DRM, HDR, subtitle rendering, rotation metadata, AirPlay and system-wide picture-in-picture are outside this implementation.

## Native reference and calibration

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
