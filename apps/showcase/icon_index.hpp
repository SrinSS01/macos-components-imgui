#pragma once
#include <macui/icons.hpp>
#include <string>
#include <vector>

namespace Icons {
struct Usage {
  std::string title, path, glyph, points, weight;
};
struct Entry {
  const MacUI::BundledIcon *icon;
  std::string name, code, search;
  std::vector<Usage> examples;
};
struct Index {
  std::vector<Entry> entries;
  std::vector<std::string> categories{"All categories"};
  Index();
  std::vector<int> find(int category, const std::string &query) const;
};
} // namespace Icons
