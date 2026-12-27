// The native capture files are only decoded in this inspection page. They
// never enter widget generation, the font atlas, or a material render pass.
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <macui/field.hpp>
#include <macui/selection.hpp>
#include <macui/views.hpp>
#ifdef __EMSCRIPTEN__
#include "web_images.hpp"
#else
#include <png.h>
#endif
#include <string_view>
#include <utility>

using namespace MacUI;
namespace {
namespace fs = std::filesystem;
const fs::path root = MACUI_ROOT;
const auto visual = root / "tests/visual";
const auto reports = visual / "current/report";

std::string read(const fs::path &name) {
  std::ifstream in(name);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Readers for the exact scalar fields emitted by compare.py and
// switch_motion.py. The first scalar occurrence comes before the boolean gates
// with the same names.
std::string_view scalar(std::string_view json, const std::string &key) {
  auto pos = json.find('"' + key + '"');
  if (pos == json.npos || (pos = json.find(':', pos)) == json.npos)
    return {};
  pos = json.find_first_not_of(" \n\r\t", pos + 1);
  if (pos == json.npos)
    return {};
  if (json[pos] == '"')
    return json.substr(pos + 1, json.find('"', pos + 1) - pos - 1);
  return json.substr(pos, json.find_first_of(" \n,\r\t}", pos) - pos);
}
double number(std::string_view json, const std::string &key) {
  auto field = scalar(json, key);
  double value;
  if (!field.empty()) {
    auto parsed = std::from_chars(field.data(), field.data() + field.size(), value);
    if (parsed.ec == std::errc() && parsed.ptr == field.data() + field.size() &&
        std::isfinite(value))
      return value;
  }
  return std::numeric_limits<double>::quiet_NaN();
}
std::string fmt(double x, int digits = 2) {
  if (!std::isfinite(x))
    return "—";
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*f", digits, x);
  return buf;
}
std::string lowercase(std::string value) {
  for (auto &c : value)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return value;
}

struct InspectionImage {
  static constexpr int width = 320, height = 160;
  struct Run {
    int x, y, length;
    Color color;
  };
  std::vector<Run> runs;
  std::vector<unsigned char> pixels;
  void load(const fs::path &path) {
    runs.clear();
    pixels.clear();
#ifdef __EMSCRIPTEN__
    pixels.resize(width * height * 3);
    if (!WebImages::read(path, width, height, 3, pixels.data()))
      pixels.clear();
#else
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, path.string().c_str()))
      return;
    if (image.width == width && image.height == height) {
      image.format = PNG_FORMAT_RGB;
      pixels.resize(PNG_IMAGE_SIZE(image));
      if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr))
        pixels.clear();
    }
    png_image_free(&image);
#endif
    if (pixels.empty())
      return;
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) {
        auto p = &pixels[3 * (y * width + x)];
        Color color = IM_COL32(p[0], p[1], p[2], 255);
        if (x && runs.back().color == color)
          ++runs.back().length;
        else
          runs.push_back({x, y, 1, color});
      }
    }
  }
  std::string sample(int x, int y) const {
    if (pixels.empty())
      return "—";
    auto p = &pixels[3 * (y * width + x)];
    char buf[10];
    std::snprintf(buf, sizeof buf, "#%02X%02X%02X", p[0], p[1], p[2]);
    return buf;
  }
  void paint(Context &u, Rect r) const {
    u.outline(r.inset(-1), u.theme.face());
    if (runs.empty())
      u.text(r, "No 320 × 160 capture", 12, u.theme.muted(), true);
    float dx = r.w / width, dy = r.h / height;
    for (auto &run : runs)
      u.fill({r.x + run.x * dx, r.y + run.y * dy, float(run.length) * dx, dy}, run.color);
  }
};

struct Gallery {
  std::array<InspectionImage, 4> images;
  std::vector<std::string> names, visible;
  std::string selected = "glass", filter, loaded, status;
  std::array<std::string, 6> values;
  std::string conditions, gateDetails;
  int index = 0;
  Gallery() { scan(); }
  void scan() {
    names.clear();
    loaded.clear();
    auto summary = read(reports / "summary.json");
    std::error_code error;
    for (auto &item : fs::recursive_directory_iterator(reports, error)) {
      if (item.path().filename() != "metrics.json")
        continue;
      auto key = item.path().parent_path().lexically_relative(reports).generic_string();
      // Discard orphaned directories from earlier comparison runs.
      auto entry = summary.find('"' + key + '"');
      if (entry == std::string::npos)
        continue;
      auto next = summary.find("\n    \"", entry);
      if (summary.substr(entry, next - entry).find("\"changed_pixels\"") == std::string::npos)
        continue;
      names.push_back(key);
    }
    std::sort(names.begin(), names.end(), [](const auto &a, const auto &b) {
      bool topA = a.find('/') == a.npos, topB = b.find('/') == b.npos;
      return topA != topB ? topA : a < b;
    });
    applyFilter();
  }
  void applyFilter() {
    visible.clear();
    auto term = lowercase(filter);
    for (auto &name : names)
      if (lowercase(name).find(term) != term.npos)
        visible.push_back(name);
    auto it = std::find(visible.begin(), visible.end(), selected);
    index = it == visible.end() ? 0 : int(it - visible.begin());
  }
  void load() {
    if (selected == loaded)
      return;
    loaded = selected;
    auto png = selected + ".png";
    images[0].load(root / "reference/screenshots" / png);
    images[1].load(visual / "current/vulkan" / png);
    images[2].load(reports / selected / "heatmap.png");
    images[3].load(reports / selected / "overlay.png");
    auto json = read(reports / selected / "metrics.json");
    status = scalar(json, "status");
    if (std::any_of(images.begin(), images.end(), [](auto &im) { return im.runs.empty(); }))
      status = "incomplete capture";
    if (!status.empty())
      status[0] = char(std::toupper(static_cast<unsigned char>(status[0])));
    values = {fmt(number(json, "ssim"), 5),
              fmt(number(json, "mae"), 3),
              fmt(number(json, "delta_e_2000_median"), 3),
              fmt(number(json, "edge_max_px")),
              fmt(number(json, "baseline_error_px")),
              fmt(number(json, "changed_pixels"), 0)};
    auto prop = [&](const char *key) { return std::string(scalar(json, key)); };
    conditions = "Reference    " + prop("appearance") + "   ·   " + prop("controlSize") +
                 "   ·   " + prop("state") + "   ·   " + prop("background");
    auto gateStart = json.find("\"gates\"");
    gateDetails.clear();
    if (gateStart != json.npos) {
      std::string_view gates = std::string_view(json).substr(gateStart);
      constexpr std::pair<const char *, const char *> limits[] = {
          {"ssim", "SSIM below 0.99"},
          {"delta_e", "median ΔE00 above 1"},
          {"frame_max_px", "frame error above 1 px"},
          {"edge_max_px", "edge error above 1 px"},
          {"baseline_error_px", "baseline error above 1 px"}};
      for (auto [k, description] : limits)
        if (scalar(gates, k) == "false") {
          if (!gateDetails.empty())
            gateDetails += "   ·   ";
          gateDetails += description;
        }
      if (status == "Validation pending") {
        auto blockers = json.find("\"blockers\"");
        if (blockers != json.npos) {
          auto start = json.find('"', blockers + 10);
          if (start < gateStart)
            gateDetails =
                "Pending    " + json.substr(start + 1, json.find('"', start + 1) - start - 1);
        }
      } else if (gateDetails.empty())
        gateDetails = "All recorded static checks passed for this capture.";
      else
        gateDetails = "Failed checks    " + gateDetails;
    }
  }
  void draw(Context &u, Rect r) {
    auto x = r.x, y = r.y, w = r.w;
    if (field(u, "Filter cases", {x, y, 200, 26}, filter, Field::Search, "Filter captures"))
      applyFilter();
    if (u.button("Refresh", {x + w - 75, y, 75, 26}, "Reload"))
      scan();
    if (visible.empty()) {
      u.text({x, y + 72, w, 26},
             names.empty() ? "Run tools/capture/regress.py to generate reports."
                           : "No matching captures",
             14, u.theme.muted(), true);
      return;
    }
    int count = int(visible.size());
    if (u.button("Previous capture", {x + 212, y, 30, 26}, "‹"))
      index = (index + count - 1) % count;
    if (u.button("Next capture", {x + w - 117, y, 30, 26}, "›"))
      index = (index + 1) % count;
    selected = visible[index];
    load();
    u.text({x + 249, y, w - 373, 26},
           selected + "     " + std::to_string(index + 1) + " / " + std::to_string(count), 13,
           0, true);
    constexpr const char *titles[] = {"Native macOS", "Vulkan capture", "Pixel error",
                                      "50% overlay"};
    float spacing = std::clamp((r.h - 513) * .18f, 0.f, 18.f);
    float left = std::round(x + (w * .5f - 320) * .5f);
    std::string hover;
    for (int i = 0; i < 4; i++) {
      Rect box{std::round(left + (i % 2) * w * .5f),
               std::round(y + 58 + (i / 2) * (193 + spacing)), 320, 160};
      u.text({box.x, box.y - 24, 320, 22}, titles[i], 13);
      // One physical framebuffer pixel per source sample, including on Retina.
      auto scale = ImGui::GetIO().DisplayFramebufferScale;
      if (scale.x >= 1 && scale.y >= 1) {
        box.x = std::round((box.x + 160) * scale.x - 160) / scale.x;
        box.y = std::round((box.y + 80) * scale.y - 80) / scale.y;
        box.w = 320 / scale.x;
        box.h = 160 / scale.y;
      }
      images[i].paint(u, box);
      if (ImGui::IsMouseHoveringRect(box.min(), box.max())) {
        auto m = ImGui::GetIO().MousePos;
        int a = std::clamp(int((m.x - box.x) * 320 / box.w), 0, 319),
            b = std::clamp(int((m.y - box.y) * 160 / box.h), 0, 159);
        hover = "(" + std::to_string(a) + ", " + std::to_string(b) + ")     " +
                images[0].sample(a, b) + "  →  " + images[1].sample(a, b);
      }
    }
    float bottom = y + 417 + spacing;
    u.text({x, bottom, w * .43f, 24}, status, 13,
           status == "Within static tolerance" ? rgb(u.theme.dark ? 0x6bdf8a : 0x147444)
                                               : u.theme.ink());
    u.text({x + w * .43f, bottom, w * .57f, 24},
           hover.empty() ? "25F84   ·   320 × 160   ·   Hover to inspect RGB" : hover, 12,
           u.theme.muted());
    group(u, {x, bottom + 29, w, 60});
    constexpr const char *labels[] = {"SSIM",      "MAE",           "Median ΔE00",
                                      "Edge (px)", "Baseline (px)", "Changed px"};
    for (int i = 0; i < 6; ++i) {
      Rect cell{x + w * i / 6, bottom + 34, w / 6, 21};
      u.text(cell, labels[i], 11, u.theme.muted(), true);
      cell.y += 22;
      u.text(cell, values[i], 14, 0, true);
    }
    float yInfo = bottom + 101;
    if (yInfo + 21 <= y + r.h)
      u.text({x, yInfo, w, 21}, gateDetails, 12, u.theme.muted());
    if (yInfo + 46 <= y + r.h)
      u.text({x, yInfo + 25, w, 21}, conditions, 12, u.theme.muted());
  }
};

struct Point {
  double t, x, y = 80;
};
struct Motion {
  std::vector<Point> native;
  // Fitted switch response. The shipped UI doesn't add capture latency.
  float omega = (13.578925f - 4) / 26, damping = (.724469f - .15f) / 1.35f, delay = 0;
  float position = 1;
  int cadence = 1;
  bool playing = false;
  double fittedDelay = 0;
  Motion() {
    auto data = read(visual / "results/motion.json");
    fittedDelay = number(data, "delay_s");
    std::string_view view(data);
    for (auto p = view.find("\"seconds\""); p != view.npos; p = view.find("\"seconds\"")) {
      view.remove_prefix(p);
      auto sample = view.substr(0, view.find('}'));
      double t = number(sample, "seconds"), x = number(sample, "x_px"),
             y = number(sample, "y_px");
      if (std::isfinite(t) && std::isfinite(x) && std::isfinite(y))
        native.push_back({t, x, y});
      view.remove_prefix(1);
    }
  }
  std::vector<Point> trajectory() const {
    constexpr double intervals[] = {1. / 30, 1. / 120, 1. / 75, 1. / 60, 1. / 90};
    constexpr int fps[] = {30, 60, 120, 0};
    double time = 0;
    int i = 0;
    Spring spring;
    std::vector<Point> v{{0, native.front().x}};
    while (time < 1.) {
      double step = cadence == 3 ? intervals[i++ % 5] : 1. / fps[cadence];
      double elapsed = std::clamp(time + step - delay * .1, 0., step);
      spring.advance(1, elapsed, 4 + 26 * omega, .15 + 1.35 * damping);
      time += step;
      v.push_back({time, native.front().x + spring.x * (native.back().x - native.front().x)});
    }
    return v;
  }
  void draw(Context &u, Rect r) {
    float x = r.x, y = r.y, w = r.w;
    if (native.size() < 2) {
      u.text(r, "Missing switch trajectory. Run switch_motion.py.", 14, u.theme.muted(), true);
      return;
    }
    u.text({x, y, w - 320, 28}, "Switch thumb position", 16);
    segments(u, "Replay cadence", {x + w - 306, y, 306, 28},
             {"30 Hz", "60 Hz", "120 Hz", "Variable"}, cadence);
    float extra = std::clamp(r.h - 515, 0.f, 110.f);
    float base = y + 344 + extra;
    if (u.theme.reduceMotion) {
      playing = false;
      if (u.button("Next frame", {x, base, 85, 26}, "Step", Style::Prominent)) {
        auto frames = trajectory();
        auto next = std::find_if(frames.begin(), frames.end(),
                                 [&](Point p) { return p.t > position * .8 + 1e-6; });
        position = next == frames.end() || next->t > .8001 ? 0 : float(next->t / .8);
      }
    } else if (u.button("Replay", {x, base, 85, 26}, playing ? "Pause" : "Replay",
                        Style::Prominent)) {
      playing = !playing;
      if (position >= 1)
        position = 0;
    }
    if (playing) {
      position = std::min(1., position + u.delta / .8);
      if (position >= 1)
        playing = false;
    }
    if (slider(u, "Replay time", {x + 106, base + 5, w - 202, 16}, position))
      playing = false;
    u.text({x + w - 78, base, 78, 26}, fmt(position * 800, 0) + " ms", 13, 0, true);
    float stride = (w - 36) / 3;
    auto tune = [&](int col, const char *id, float &normalized, double factor, double min,
                    const char *units) {
      float left = x + col * (stride + 18);
      slider(u, id, {left, base + 79, stride, 16}, normalized);
      u.text({left, base + 44, stride, 26},
             std::string(id) + "   " + fmt(normalized * factor + min) + " " + units, 13);
    };
    tune(0, "Frequency", omega, 26, 4, "rad/s");
    tune(1, "Damping ratio", damping, 1.35, .15, "");
    tune(2, "Delay", delay, 100, 0, "ms");
    if (u.button("Control settings", {x, base + 128, 146, 26}, "Switch defaults")) {
      omega = (13.578925f - 4) / 26;
      damping = (.724469f - .15f) / 1.35f;
      delay = 0;
    }
    if (std::isfinite(fittedDelay) &&
        u.button("Capture delay", {x + 157, base + 128, 151, 26}, "Use fitted delay"))
      delay = float(fittedDelay * 10);
    u.text({x + 324, base + 128, w - 324, 26},
           u.theme.reduceMotion ? "Reduce Motion is on. Scrub to inspect."
                                : "Delay may include recording latency.",
           12, u.theme.muted());
    auto model = trajectory();
    auto at = [&](double time) {
      auto upper = std::lower_bound(model.begin() + 1, model.end(), time,
                                    [](auto p, double t) { return p.t < t; });
      if (upper == model.end())
        return model.back().x;
      auto lower = upper - 1;
      return std::lerp(lower->x, upper->x, (time - lower->t) / (upper->t - lower->t));
    };
    double sum = 0, peak = 0;
    int count = 0;
    for (auto p : native)
      if (p.t >= 0 && p.t <= .8) {
        double err = std::hypot(p.x - at(p.t), p.y - 80);
        peak = std::max(peak, err);
        sum += err * err;
        ++count;
      }
    group(u, {x, y + 42, w, 285 + extra});
    Color nativeInk = u.theme.ink(), ink = u.theme.accent;
    u.draw->AddCircleFilled({x + 24, y + 66}, 3.5f, nativeInk);
    u.text({x + 36, y + 54, 135, 24}, "Native samples", 12);
    u.draw->AddLine({x + 157, y + 66}, {x + 178, y + 66}, ink, 2);
    u.text({x + 185, y + 54, 145, 24}, "Spring model", 12);
    if (count)
      u.text({x + w - 297, y + 54, 288, 24},
             "RMS " + fmt(std::sqrt(sum / count)) + " px      Peak " + fmt(peak) + " px", 12,
             u.theme.muted());
    Rect chart{x + 69, y + 91, w - 113, 186 + extra};
    auto pt = [&](double time, double pos) {
      return ImVec2{chart.x + chart.w * float(time / .8),
                    chart.y + chart.h * float((182 - pos) / 34)};
    };
    for (int px : {151, 157, 163, 169, 175, 181}) {
      auto a = pt(0, px);
      u.text({x + 14, a.y - 10, 50, 20}, std::to_string(px) + " px", 11, u.theme.muted());
      separator(u, {chart.x, a.y, chart.w, 1});
    }
    for (int ms = 0; ms <= 800; ms += 100) {
      auto a = pt(ms * .001, 148);
      u.text({a.x - 32, a.y + 5, 64, 20}, std::to_string(ms) + " ms", 11, u.theme.muted(),
             true);
    }
    u.draw->PushClipRect(chart.min(), chart.max(), true);
    for (size_t i = 1; i < model.size(); ++i) {
      auto a = model[i - 1], b = model[i];
      u.draw->AddLine(pt(a.t, a.x), pt(b.t, b.x), ink, 2);
      u.draw->AddCircleFilled(pt(a.t, a.x), 1.8f, ink);
    }
    // Plot actual visible observations only. The sparse recording has gaps.
    for (auto p : native)
      if (p.t >= 0)
        u.draw->AddCircleFilled(pt(p.t, p.x), 3, nativeInk);
    u.draw->PopClipRect();
    auto cursor = pt(position * .8, at(position * .8));
    u.fill({cursor.x, chart.y, 1, chart.h}, ink);
    u.draw->AddCircleFilled(cursor, 6, ink);
    // Use the same one-pixel criterion and actual sample times as replay.py.
    auto settle = [](const std::vector<Point> &v) {
      size_t first = v.size() - 1;
      while (first && std::hypot(v[first - 1].x - v.back().x, v[first - 1].y - v.back().y) <= 1)
        --first;
      return first + 1 < v.size() ? fmt(1000 * v[first].t, 1) + " ms" : "unresolved";
    };
    u.text({x, base + 101, w, 20},
           "Sampled settling time     Native  " + settle(native) + "      Model  " +
               settle(model),
           11, u.theme.muted());
  }
};
} // namespace

void comparison(MacUI::Context &u, MacUI::Rect r, bool motion) {
  ImGui::PushID(motion ? "motion" : "comparison");
  if (motion) {
    static Motion demo;
    demo.draw(u, r);
  } else {
    static Gallery gallery;
    gallery.draw(u, r);
  }
  ImGui::PopID();
}
