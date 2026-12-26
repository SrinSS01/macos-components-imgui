#pragma once
#include <macui/player_tracks.hpp>
#include <algorithm>
#include <memory>
#include <utility>
#ifdef MACUI_FFMPEG
#include "movie.hpp"
#endif

namespace Showcase {
using MacUI::TrackKind;
using MacUI::TrackMenu;
using MacUI::TrackProvider;

// Simple provider for the original silent animation. Selection and timed
// cues belong to the source, so the renderer has no language-specific code.
class DemoTracks final : public TrackProvider {
  std::string language = "off";

public:
  TrackMenu menu(TrackKind kind) const override {
    if (kind == TrackKind::Audio)
      return {"Audio", {}, {}, "No audio available"};
    return {"Subtitles", {{"auto", "Auto (Recommended)"}, {"off", "Off"},
                          {"en", "English"}, {"fr", "French"}, {"es", "Spanish"}},
            language, {}};
  }
  bool select(TrackKind kind, std::string_view id) override {
    if (kind != TrackKind::Subtitles)
      return false;
    for (const auto &option : menu(kind).options) {
      if (id == option.id) {
        language = id;
        return true;
      }
    }
    return false;
  }
  std::string captionAt(double time) override {
    if (language == "off")
      return {};
    constexpr const char *cues[][3] = {
        {"Birds drift over the mountains.", "A sailboat crosses the lake.",
         "The sun sets behind the ridge."},
        {"Des oiseaux survolent les montagnes.", "Un voilier traverse le lac.",
         "Le soleil se couche derrière la crête."},
        {"Unas aves sobrevuelan las montañas.", "Un velero cruza el lago.",
         "El sol se pone tras la montaña."}};
    return cues[language == "fr" ? 1 : language == "es" ? 2 : 0]
               [time < 30 ? 0 : time < 80 ? 1 : 2];
  }
};

#ifdef MACUI_FFMPEG
// Movie uses fixed per-file stream indices. The IDs survive selection changes
// and do not depend on labels. Each provider owns the lifetime of its source.
class MovieTracks final : public TrackProvider {
  std::shared_ptr<Movie> movie;
  std::string subtitles;
  int cueTrack = -1;
  std::string &problem;

public:
  MovieTracks(std::shared_ptr<Movie> source, std::string &error)
      : movie(std::move(source)), subtitles(movie->subtitleTracks().empty() ? "off" : "auto"),
        cueTrack(movie->defaultSubtitleTrack()), problem(error) {}

  TrackMenu menu(TrackKind kind) const override {
    const bool subs = kind == TrackKind::Subtitles;
    const auto &labels = subs ? movie->subtitleTracks() : movie->audioTracks();
    TrackMenu result;
    if (subs) {
      result.title = "Subtitles";
      result.options = {{"auto", "Auto (Recommended)", !labels.empty()}, {"off", "Off"}};
      result.selectedId = subtitles;
    } else {
      result.title = "Audio";
      result.emptyLabel = "No audio available";
      result.selectedId = std::to_string(movie->audioTrack());
    }
    for (size_t i = 0; i < labels.size(); ++i)
      result.options.push_back({std::to_string(i), labels[i]});
    return result;
  }

  bool select(TrackKind kind, std::string_view id) override {
    if (kind == TrackKind::Subtitles && (id == "auto" || id == "off")) {
      subtitles = id;
      cueTrack = id == "auto" ? movie->defaultSubtitleTrack() : -1;
      return true;
    }
    const auto &labels = kind == TrackKind::Audio ? movie->audioTracks() : movie->subtitleTracks();
    for (size_t i = 0; i < labels.size(); ++i) {
      if (id != std::to_string(i))
        continue;
      if (kind == TrackKind::Audio) {
        bool ok = movie->selectAudio(int(i));
        problem = ok ? "" : "Could not switch audio tracks.";
        return ok;
      }
      subtitles = id;
      cueTrack = int(i);
      return true;
    }
    return false;
  }
  std::string captionAt(double time) override {
    return cueTrack < 0 ? std::string{} : movie->subtitleAt(cueTrack, time);
  }
};
#endif

// Only --player-reference tv-wide uses the captured episode metadata.
// The two extra rows per list exercise the overflow indicator.
class ReferenceTracks final : public TrackProvider {
public:
  TrackMenu menu(TrackKind kind) const override {
    if (kind == TrackKind::Subtitles)
      return {"Subtitles",
              {{"auto", "Auto (Recommended)"}, {"off", "Off"}, {"en", "English"},
               {"ar", "Arabic"}, {"bg", "Bulgarian"}, {"yue", "Cantonese, Traditional"},
               {"zh-Hans", "Chinese, Simplified"}, {"zh-Hant", "Chinese, Traditional"},
               {"cs", "Czech"}, {"da", "Danish"}, {"nl", "Dutch"}, {"et", "Estonian"}},
              "auto", {}};
    return {"Audio",
            {{"en", "Original: English"}, {"en-ad", "Original: English AD"},
             {"fr-CA", "French (Canada)"}, {"fr-CA-ad", "French (Canada) AD"},
             {"fr-FR", "French (France)"}, {"fr-FR-ad", "French (France) AD"},
             {"de", "German"}, {"de-ad", "German AD"}},
            "en", {}};
  }
  bool select(TrackKind, std::string_view) override { return false; }
};
} // namespace Showcase
