#include "icon_index.hpp"
#include "icon_tables.hpp"
#include <cstdio>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace Icons {
namespace {
std::string normalize(std::string s) {
  for (char &c : s) {
    auto ch = static_cast<unsigned char>(c);
    c = (ch == '-' || ch == '.' || ch == '|' || ch == '_' || ch == '/')
            ? ' '
            : char(std::tolower(ch));
  }
  return s;
}
std::vector<std::string> split(const std::string &s, char sep) {
  std::vector<std::string> result;
  std::istringstream stream(s);
  for (std::string item; std::getline(stream, item, sep);)
    result.push_back(item);
  return result;
}
void read(const unsigned char *data, auto callback) {
  std::istringstream input(reinterpret_cast<const char *>(data));
  std::string line;
  std::getline(input, line);
  while (std::getline(input, line)) {
    if (line.ends_with('\r'))
      line.pop_back();
    callback(split(line, '\t'));
  }
}
} // namespace

Index::Index() {
  // Derive every tile from the embedded font catalogue.
  std::unordered_map<const MacUI::BundledIcon *, size_t> lookup;
  for (const auto &icon : MacUI::bundledIcons()) {
    char code[16];
    std::snprintf(code, sizeof code, "U+%04X", icon.code);
    Entry e{&icon, std::string(icon.name), code};
    e.search = e.name + " " + code + " " + std::string(icon.category) + " " +
               std::string(icon.aliases) + " " + std::string(icon.style) + " " +
               std::string(icon.tags);
    if (std::find(categories.begin(), categories.end(), icon.category) == categories.end())
      categories.emplace_back(icon.category);
    lookup.emplace(&icon, entries.size());
    entries.push_back(std::move(e));
  }
  std::sort(categories.begin() + 1, categories.end());

  // Project labels are search terms on real icons, never separate tiles.
  auto project = [&](const auto &r, bool musicCraft, bool spec) {
    if (r.size() != (spec ? 5 : 3) && (spec || r.size() != 2))
      throw std::runtime_error("Malformed icon use");
    const auto &label = r[spec ? 0 : 1];
    const auto &symbol = spec ? r[1] : r.size() > 2 && !r[2].empty() ? r[2] : label;
    const auto *icon = MacUI::bundledIcon(symbol);
    if (!icon)
      return;
    auto &entry = entries[lookup.at(icon)];
    Usage use;
    use.title = (musicCraft ? "Music Craft / " : "Showcase / ") + label;
    use.path = spec ? "src/ui/components/music_icons.cpp" : r[0];
    if (spec) {
      use.glyph = label;
      use.points = r[2];
      use.weight = r[4];
    }
    entry.search += " " + symbol + " " + use.title + " " + use.path;
    entry.examples.push_back(std::move(use));
  };
  read(showcase, [&](const auto &r) { project(r, false, false); });
  read(music, [&](const auto &r) { project(r, true, true); });
  read(music_custom, [&](const auto &r) { project(r, true, false); });
  for (auto &e : entries)
    e.search = normalize(std::move(e.search));
}

std::vector<int> Index::find(int category, const std::string &query) const {
  const auto q = normalize(query);
  const auto terms = split(q, ' ');
  std::vector<int> matches, exact;
  for (int i = 0; i < entries.size(); ++i) {
    const auto &e = entries[i];
    if (category && e.icon->category != categories.at(category))
      continue;
    if (!std::all_of(terms.begin(), terms.end(), [&](const auto &term) {
          return e.search.find(term) != std::string::npos;
        }))
      continue;
    const bool best =
        !q.empty() && (normalize(e.name) == q ||
                       ("|" + std::string(e.icon->aliases) + "|").find("|" + query + "|") !=
                           std::string::npos);
    (best ? exact : matches).push_back(i);
  }
  exact.insert(exact.end(), matches.begin(), matches.end());
  return exact;
}
} // namespace Icons
