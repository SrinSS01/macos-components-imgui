#include <macui/icons.hpp>
#include "icon_index.hpp"
#include <iostream>
#include <set>

#define REQUIRE(x)                                                                             \
  do {                                                                                         \
    if (!(x)) {                                                                                \
      std::cerr << #x << "\n";                                                                 \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)
int main() {
  using namespace Icons;
  Index index;
  const auto all = index.find(0, "");
  REQUIRE(all.size() == 8533);
  REQUIRE(index.categories.size() == 11);
  REQUIRE(all.size() == MacUI::bundledIcons().size());
  REQUIRE(index.entries.size() == all.size());
  std::set<std::string> names;
  int uses = 0, glyphs = 0;
  for (int row : all) {
    const auto &e = index.entries.at(row);
    REQUIRE(names.insert(e.name).second);
    REQUIRE(e.icon && e.icon->name == e.name);
    REQUIRE(MacUI::bundledIcon(e.name) == e.icon);
    for (const auto &use : e.examples) {
      ++uses;
      glyphs += !use.glyph.empty();
    }
  }
  REQUIRE(uses == 154 && glyphs == 36);
  auto first = [&](const std::string &query) -> const Entry & {
    return index.entries.at(index.find(0, query).at(0));
  };
  REQUIRE(first("U+E0CA").name == "square.and.arrow.up");
  REQUIRE(first("share").name == "square.and.arrow.up");
  REQUIRE(first("PLAY fill").name == "play.fill");
  REQUIRE(first("LyricsBubble").name == "quote.bubble");
  REQUIRE(first("Open Audio File shortcut").name == "command");
  REQUIRE(first("Window resize grip").name == "window.resize.grip");
  REQUIRE(first("sidebar motion overlapping").name == "circle.overlapping.circles");
  for (auto query : {"com.apple.news", "NSImageNameActionTemplate", "nothing_like_this_symbol"})
    REQUIRE(index.find(0, query).empty());
  REQUIRE(first("U+E31F").name == "0.circle");
  REQUIRE(first("U+F0854").name == "zzz");
  REQUIRE(first("textformat.characters.ml").name == "textformat.characters.ml");
  REQUIRE(index.entries.at(6399).icon->code == 0xf8ff);
  REQUIRE(index.entries.at(6400).icon->code == 0xf0000);
  size_t categorized = 0;
  for (int i = 1; i < index.categories.size(); ++i) {
    const auto rows = index.find(i, "");
    REQUIRE(!rows.empty());
    for (int id : rows)
      REQUIRE(index.entries.at(id).icon->category == index.categories[i]);
    categorized += rows.size();
  }
  REQUIRE(categorized == all.size());
}
