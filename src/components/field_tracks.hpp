#pragma once
#include <macui/player.hpp>
#include <charconv>

namespace MacUI::detail {
// Compatibility adapter for hosts using the original public Player fields.
// All menu policy, including automatic captions, stays outside the renderer.
class FieldTracks final : public TrackProvider {
  Player &player;

public:
  explicit FieldTracks(Player &p) : player(p) {}

  TrackMenu menu(TrackKind kind) const override {
    const bool subs = kind == TrackKind::Subtitles;
    const auto &labels = subs ? player.subtitleTracks : player.audioTracks;
    TrackMenu result;
    if (subs) {
      bool available = player.hasCaptions || !labels.empty();
      result.title = "Subtitles";
      result.options = {{"auto", "Auto (Recommended)", available}, {"off", "Off"}};
      if (available && labels.empty())
        result.options.push_back({"0", "On"});
      result.selectedId = !player.captionsEnabled ? "off" : player.subtitleTrack < 0
                              ? "auto" : std::to_string(player.subtitleTrack);
    } else {
      result.title = "Audio";
      result.emptyLabel = "No audio available";
      result.selectedId = std::to_string(player.audioTrack);
    }
    for (size_t i = 0; i < labels.size(); ++i)
      result.options.push_back({std::to_string(i), labels[i]});
    return result;
  }

  bool select(TrackKind kind, std::string_view id) override {
    if (kind == TrackKind::Subtitles && (id == "off" || id == "auto")) {
      player.captionsEnabled = id == "auto";
      player.subtitleTrack = -1;
      return true;
    }
    int index{};
    auto end = id.data() + id.size();
    auto [ptr, ec] = std::from_chars(id.data(), end, index);
    if (ec != std::errc{} || ptr != end || index < 0)
      return false;
    if (kind == TrackKind::Audio)
      player.audioTrack = index;
    else {
      player.captionsEnabled = true;
      player.subtitleTrack = index;
    }
    return true;
  }
};
} // namespace MacUI::detail
