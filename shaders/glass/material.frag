#version 450
layout(binding=0) uniform sampler2D backdrop; // UNORM mips of encoded backdrop, see the stripe probes
layout(location=0) out vec4 color;
layout(push_constant) uniform Material {
    vec4 primary, secondary, tint;
    vec4 geometry; // radii, union smoothing distance, scale
    vec4 optics;   // scatter, displacement, rim width, shadow
    vec4 state;    // saturation, press, dark, opaque
    vec4 region;   // source origin, snapshot extent
    vec4 extra;    // debug, max mip, leading reflection axis, flags (inactive=1, sidebar=2)
} m;
vec3 linearize(vec3 c) {
    return mix(c/12.92, pow((c+0.055)/1.055, vec3(2.4)), greaterThan(c,vec3(.04045)));
}
vec3 encode(vec3 v) {
    vec3 c=clamp(v,0.,1.);
    return mix(c*12.92, 1.055*pow(c, vec3(1./2.4))-.055, greaterThan(c,vec3(.0031308)));
}
bool sidebar() {return (int(m.extra.w) & 2) != 0;}
float rect(vec2 p, vec4 r, float radius) {
    vec2 halfSize=r.zw*.5;
    float rad=clamp(sidebar()?radius:1.2464*radius,0.,min(halfSize.x,halfSize.y));
    float n=sidebar()?2.1785:2.645;
    vec2 d=abs(p-r.xy-halfSize)-halfSize+rad;
    vec2 q=max(d,vec2(0));
    return pow(dot(pow(q,vec2(n)),vec2(1)),1./n)+min(max(d.x,d.y),0.)-rad;
}
float sd(vec2 p) {
    float a=rect(p,m.primary,m.geometry.x);
    if(m.secondary.z<=0.) return a;
    float b=rect(p,m.secondary,m.geometry.y), k=m.geometry.z;
    if(k<=0.) return min(a,b);
    float h=clamp(.5+.5*(b-a)/k,0.,1.);
    return mix(b,a,h)-k*h*(1.-h);
}
float Y(vec3 c) {return dot(c,vec3(.2126,.7152,.0722));}
vec3 tap(vec2 p, float lod) {
    // Clamp to initialized texels at both trilinear levels near screen edges.
    vec2 extent=max(vec2(1.),floor(m.region.zw/exp2(ceil(lod))));
    vec2 halfTap=.5/extent;
    vec2 uv=clamp((p-m.region.xy)/m.region.zw,halfTap,1.-halfTap);
    return linearize(textureLod(backdrop,uv*(m.region.zw/vec2(textureSize(backdrop,0))),lod).rgb);
}
// Interpolate already-filtered texels in the display transfer domain for
// the measured pigment response. The compositing stage remains linear.
vec3 pigmentSample(vec2 p,float lod) {
    int l=int(round(lod));
    ivec2 limit=max(ivec2(1),ivec2(m.region.zw)>>l)-1;
    vec2 q=clamp((p-m.region.xy)/exp2(float(l))-.5,vec2(0),vec2(limit));
    ivec2 a=ivec2(q), b=min(limit,a+1);
    vec2 t=fract(q);
    vec3 nw=texelFetch(backdrop,a,l).rgb;
    vec3 ne=texelFetch(backdrop,ivec2(b.x,a.y),l).rgb;
    vec3 sw=texelFetch(backdrop,ivec2(a.x,b.y),l).rgb;
    vec3 se=texelFetch(backdrop,b,l).rgb;
    return mix(mix(nw,ne,t.x),mix(sw,se,t.x),t.y);
}
vec2 warp(vec4 bounds,float radius,vec2 p) {
    vec2 halfSize=bounds.zw*.5;
    vec2 xy=p-bounds.xy-halfSize;
    vec2 local=xy/halfSize;
    vec2 dir=sign(xy)*max(vec2(0),abs(xy)-halfSize+min(1.465*radius,min(halfSize.x,halfSize.y)));
    vec2 v=mix(dir/max(length(dir),.0001),local,vec2(.46311,1.));
    return -v/max(length(v),.0001);
}
void main() {
    vec2 p=gl_FragCoord.xy;
    float s=m.geometry.w, press=m.state.y;
    float d=sd(p)-s*press;
    float coverage=clamp(.5-d,0.,1.);
    float thickness=1.+.25*press;
    float band=s*abs(m.optics.y)*thickness;
    float slope=pow(clamp(1.+d/max(.01,.53975*band),0.,1.),3.83632);
    vec2 direction=warp(m.primary,m.geometry.x,p);
    if(m.secondary.z>0.) {
        float mixWeight=smoothstep(-.5,.5,(rect(p,m.primary,m.geometry.x)-rect(p,m.secondary,m.geometry.y))/max(1.,m.geometry.z));
        direction=mix(direction,warp(m.secondary,m.geometry.y,p),mixWeight);
    }
    vec2 delta=direction*slope*band*sign(m.optics.y);
    vec3 base=tap(p,0.);
    float radius=m.optics.x*s*thickness;
    float lod=clamp(log2(max(1.,radius)),0.,m.extra.y);
    int debug=int(m.extra.x);
    bool dark=m.state.z>.5;
    bool inactive=(int(m.extra.w)&1)!=0;
    // The native dark probe reduces the shadow amplitude by about half.
    float darkness=inactive?0.:m.optics.w*(dark?.535:1.);
    float sh=sd(p-vec2(0.,8.*s*thickness));
    float contrast=abs(Y(encode(base))-Y(pigmentSample(p,lod)));
    float sigma=(dark?17.:17.157)*s*thickness;
    float shadow=darkness*(1.+contrast)/(1.+exp(1.70*sh/sigma));
    vec3 shadowed=encode(base)*(1.-clamp(shadow,0.,1.));
    if (coverage==0. && debug==0) {
        color=vec4(shadowed,1.);
        return;
    }
    // Extend the detail pane without mirroring the shadow or the destination.
    // Sample the same live color attachment as other glass draws.
    vec2 source = p + delta;
    if (m.extra.z > 0.) source.x = m.extra.z + abs(source.x - m.extra.z);
    vec3 fine=pigmentSample(source,lod);
    vec2 off=vec2(2.*radius,2.*radius);
    vec3 ambient=.25*(pigmentSample(source+off,lod)+pigmentSample(source-off,lod)+
                     pigmentSample(source+vec2(off.x,-off.y),lod)+pigmentSample(source+vec2(-off.x,off.y),lod));
    // Infer a broad scattering term from lower contrast near the center.
    float center=smoothstep(14.*s,36.*s,-d);
    // The inactive checker has a nearly constant interior modulation.
    // Values fitted with tools/parameter-fitting/inactive.py.
    float fineWeight=inactive?(dark?.37276:.38006):.633-.118*center;
    vec3 soft=mix(ambient,fine,fineWeight);
    float lum=Y(soft);
    vec3 under=linearize(shadowed);
    vec3 layer=vec3(dark?28./255.:174./255.)+vec3((dark?.24:.306)*lum)+m.state.x*.306*(soft-lum);
    // Sidebar interiors are 250 on white and 29 on #1e1e1e in the
    // active probes. Preserve the original pigment slope for color changes.
    if(sidebar()) layer -= (dark?6.2:2.)/255.;
    if(inactive) {
        float neutral = dark ? 33.+66.*lum : 172.+75.*lum;
        float chroma = dark ? 166.627 : 166.794;
        layer=(vec3(neutral)+chroma*(m.state.x/1.94)*(soft-lum))/255.;
    }
    if (m.state.w>.5) layer=dark?vec3(.11):vec3(.99);
    vec2 rel=(p-m.primary.xy)/m.primary.zw;
    float rim=inactive?0.:clamp(d+s*m.optics.z+.55,0.,1.)*min(1.,m.optics.z*s);
    float highlight=rim*(dark?.096+.043*lum:.145-.12*lum);
    highlight*=1.+.5*(.5-rel.x)*(.5-rel.y);
    vec3 reflected=dark?(.74*(soft-lum)):(.14*(soft-lum));
    layer=linearize(clamp(layer+highlight+rim*reflected+.08*press,0.,1.));
    layer=mix(layer,linearize(m.tint.rgb),m.tint.a);
    vec3 outRGB=mix(under,layer,coverage);
    if(debug==1) outRGB=base;
    if(debug==2) outRGB=vec3(coverage);
    if(debug==3) outRGB=vec3(.5+.5*delta/max(1.,band),0.);
    if(debug==4) outRGB=linearize(soft);
    if(debug==5) outRGB=vec3(highlight*coverage);
    color=vec4(encode(outRGB),1.);
}
