#include <metal_stdlib>
using namespace metal;
// Authored format probe. Sample two neighbors with a supplied displacement.
kernel void sample_pair(texture2d<float,access::read> src [[texture(0)]],
 texture2d<float,access::write> dst [[texture(1)]], constant uint& offset [[buffer(0)]],
 uint2 p [[thread_position_in_grid]]) {
 if(p.x<src.get_width() && p.y<src.get_height())
 dst.write((src.read(p)+src.read(uint2(min(src.get_width()-1,p.x+offset),p.y)))*0.5f,p);
}
