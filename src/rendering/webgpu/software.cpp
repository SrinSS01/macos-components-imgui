// Last resort when the browser has no graphics context. Keep all pixels in
// Wasm memory, then transfer the finished image to Canvas 2D once per frame.
#include "software.hpp"
#include <emscripten/em_js.h>
#include <cstring>
#include <vector>

namespace MacUI::Software {
namespace {
using vec2 = float __attribute__((ext_vector_type(2)));
using vec3 = float __attribute__((ext_vector_type(3)));
using vec4 = float __attribute__((ext_vector_type(4)));
using ivec2 = int __attribute__((ext_vector_type(2)));
using Pixel = unsigned char __attribute__((ext_vector_type(4)));

vec2 make_vec2(float x) { return vec2(x); }
vec2 make_vec2(float x, float y) { return {x, y}; }
vec2 make_vec2(ivec2 v) { return __builtin_convertvector(v, vec2); }
ivec2 make_ivec2(int x) { return ivec2(x); }
ivec2 make_ivec2(int x, int y) { return {x, y}; }
ivec2 make_ivec2(vec2 v) { return __builtin_convertvector(v, ivec2); }
vec3 make_vec3(float x) { return vec3(x); }
vec3 make_vec3(float x, float y, float z) { return {x, y, z}; }
vec3 make_vec3(vec2 v, float z) { return {v.x, v.y, z}; }
vec4 make_vec4(vec3 v, float w) { return {v.x, v.y, v.z, w}; }

template<class T> T min(T a, T b) { return __builtin_elementwise_min(a, b); }
template<class T> T max(T a, T b) { return __builtin_elementwise_max(a, b); }
template<class T> T abs(T a) { return __builtin_elementwise_abs(a); }
template<class T> T floor(T a) { return __builtin_elementwise_floor(a); }
template<class T> T clamp(T a, T lo, T hi) { return min(max(a, lo), hi); }
template<class T> T clamp(T a, float lo, float hi) { return clamp(a, T(lo), T(hi)); }
float clamp(float a, float lo, float hi) { return min(max(a,lo),hi); }
template<class T, class U> T mix(T a, T b, U t) { return a + (b-a)*t; }
template<class T> T smoothstep(T a, T b, T t) {
  t = clamp((t-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
}
vec3 greaterThan(vec3 a, vec3 b) { return (a > b) ? vec3(1.f) : vec3(0.f); }
float dot(vec2 a, vec2 b) { return a.x*b.x + a.y*b.y; }
float dot(vec3 a, vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
float length(vec2 a) { return sqrtf(dot(a,a)); }
float length(vec3 a) { return sqrtf(dot(a,a)); }
vec2 normalize(vec2 a) { return a / length(a); }
vec2 fract(vec2 a) { return a - floor(a); }
float sign(float a) { return (a > 0) - (a < 0); }
vec2 sign(vec2 a) { return {sign(a.x), sign(a.y)}; }
vec2 tanh(vec2 a) { return {tanhf(a.x), tanhf(a.y)}; }
vec2 pow(vec2 a, vec2 b) { return {powf(a.x,b.x),powf(a.y,b.y)}; }
vec3 pow(vec3 a, vec3 b) { return {powf(a.x,b.x),powf(a.y,b.y),powf(a.z,b.z)}; }
using std::pow;
using std::round;
using std::exp;
using std::exp2;
using std::log2;
using std::ceil;
using std::sqrt;

vec4 unpack(Pixel v) { return __builtin_convertvector(v, vec4) * (1.f/255.f); }
Pixel pack(vec4 v) { return __builtin_convertvector(clamp(v,0.f,1.f)*255.f+.5f, Pixel); }
struct Image {
  int w, h;
  std::vector<Pixel> pixels;
  void resize(int x, int y) {
    w = x;
    h = y;
    pixels.resize(w*h);
  }
};
vec4 bilinear(const Pixel *pixels, int w, int h, vec2 point) {
  vec2 p = clamp(point, vec2(0.f), make_vec2(w-1,h-1));
  int x = int(p.x), y = int(p.y);
  int next = min(x+1,w-1);
  auto *row = pixels + y*w;
  auto *below = y+1 < h ? row+w : row;
  return mix(mix(unpack(row[x]), unpack(row[next]), p.x-x),
             mix(unpack(below[x]), unpack(below[next]), p.x-x), p.y-y);
}

Image frame, backdrop[6];
vec2 scale;
struct Uniforms {
  vec4 primary, secondary, tint, geometry, optics, state, region, extra;
} m;
ivec2 textureSize(Image *, int level) { return {frame.w >> level,frame.h >> level}; }
vec4 texelFetch(Image *levels, ivec2 p, int i) {
  const auto &l = levels[i];
  return unpack(l.pixels[p.y*l.w+p.x]);
}
vec4 textureLod(Image *levels, vec2 uv, float lod) {
  auto sample = [&](int i) {
    auto &l = levels[i];
    vec2 extent = make_vec2(max(1,frame.w>>i),max(1,frame.h>>i));
    return bilinear(l.pixels.data(),l.w,l.h,uv*extent-.5f);
  };
  lod = clamp(lod,0.f,m.extra.y);
  int level = int(lod);
  vec4 a = sample(level);
  return lod == level ? a : mix(a,sample(level+1),lod-level);
}
#include "software_material.inc"
}

void begin(int w, int h, ImVec2 factor) {
  scale = {factor.x, factor.y};
  frame.resize(w,h);
  std::fill(frame.pixels.begin(),frame.pixels.end(),Pixel{0,0,0,255});
}

void glass(const detail::MaterialPass &pass) {
  static_assert(sizeof(m) == sizeof(pass.uniform));
  std::memcpy(&m, pass.uniform, sizeof(m));
  int left = int(m.region.x), top = int(m.region.y);
  auto &base = backdrop[0];
  if ((int(m.extra.w) & 4096) != 0) {
    if (base.w != int(m.region.z) || base.h != int(m.region.w))
      return;
    for (int y = pass.y; y < pass.y + pass.height; ++y)
      for (int x = pass.x; x < pass.x + pass.width; ++x) {
        auto &pixel = frame.pixels[y*frame.w+x];
        pixel = pack(mix(unpack(pixel), unpack(base.pixels[(y-top)*base.w+x-left]), m.tint.w));
      }
    return;
  }
  base.resize(int(m.region.z),int(m.region.w));
  for (int y = 0; y < base.h; ++y)
    std::copy_n(frame.pixels.data() + (top+y)*frame.w + left, base.w,
                base.pixels.data() + y*base.w);
  for (int i = 1; i <= int(m.extra.y); ++i) {
    auto &src = backdrop[i-1], &dst = backdrop[i];
    dst.resize(max(1,src.w/2),max(1,src.h/2));
    vec2 step = make_vec2(src.w,src.h)/make_vec2(dst.w,dst.h);
    for (int y = 0; y < dst.h; ++y)
      for (int x = 0; x < dst.w; ++x)
        dst.pixels[y*dst.w+x] = pack(bilinear(src.pixels.data(),src.w,src.h,
                                             (make_vec2(x,y)+.5f)*step-.5f));
  }
  for (int y = pass.y; y < pass.y+pass.height; ++y)
    for (int x = pass.x; x < pass.x+pass.width; ++x) {
      vec4 result;
      shade(make_vec2(x,y)+.5f,result);
      frame.pixels[y*frame.w+x] = pack(result);
    }
}

struct Vertex {
  vec2 p, uv;
  vec4 color;
};
float cross(vec2 a, vec2 b) { return a.x*b.y-a.y*b.x; }
// Top-left rule assigns a shared edge to just one of the adjacent triangles.
bool inside(float edge, vec2 d) {
  return edge > 0 || (edge == 0 && (d.y < 0 || (d.y == 0 && d.x > 0)));
}

void draw(const ImDrawList &list, const ImDrawCmd &cmd, int x0, int y0, int x1, int y1) {
  const auto *texture = cmd.TexRef._TexData;
  if (!texture || !texture->Pixels)
    return;
  const auto *pixels = reinterpret_cast<const Pixel *>(texture->Pixels);
  const int tw = texture->Width, th = texture->Height;
  auto vertex = [&](unsigned i) {
    auto &v = list.VtxBuffer[cmd.VtxOffset+list.IdxBuffer[cmd.IdxOffset+i]];
    return Vertex{make_vec2(v.pos.x,v.pos.y)*scale, make_vec2(v.uv.x*tw,v.uv.y*th)-.5f,
                  unpack(__builtin_bit_cast(Pixel,v.col))};
  };
  for (unsigned i = 0; i+2 < cmd.ElemCount; i += 3) {
    Vertex a = vertex(i), b = vertex(i+1), c = vertex(i+2);
    float area = cross(b.p-a.p,c.p-a.p);
    if (!area) continue;
    if (area < 0) {
      std::swap(b,c);
      area = -area;
    }
    vec2 lo = min(a.p,min(b.p,c.p)), hi = max(a.p,max(b.p,c.p));
    int left = max(x0,int(lo.x)), top = max(y0,int(lo.y));
    int right = min(x1,int(ceil(hi.x))), bottom = min(y1,int(ceil(hi.y)));
    for (int y = top; y < bottom; ++y)
      for (int x = left; x < right; ++x) {
        vec2 p = make_vec2(x,y)+.5f;
        float u = cross(c.p-b.p,p-b.p), v = cross(a.p-c.p,p-c.p), w = cross(b.p-a.p,p-a.p);
        if (!inside(u,c.p-b.p) || !inside(v,a.p-c.p) || !inside(w,b.p-a.p))
          continue;
        vec2 uv = (a.uv*u + b.uv*v + c.uv*w)/area;
        vec4 rgba = (a.color*u + b.color*v + c.color*w)/area * bilinear(pixels,tw,th,uv);
        auto &pixel = frame.pixels[y*frame.w+x];
        pixel = pack(make_vec4(mix(unpack(pixel).rgb,rgba.rgb,rgba.a),1.f));
      }
  }
}

EM_JS(void, present, (const void *p, int w, int h), {
  const pixels = new Uint8ClampedArray(HEAPU8.buffer, p, w*h*4);
  Module.macuiRenderer.context.putImageData(new ImageData(pixels, w, h), 0, 0);
});
void end() { present(frame.pixels.data(),frame.w,frame.h); }
} // namespace MacUI::Software
