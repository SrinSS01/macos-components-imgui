#version 450
layout(binding=0) uniform sampler2D backdrop; // UNORM mips of encoded backdrop, see the stripe probes
layout(location=0) out vec4 color;
layout(push_constant) uniform Material {
    vec4 primary, secondary, tint;
    vec4 geometry; // radii, union smoothing distance, scale
    vec4 optics;   // scatter, displacement, rim width, shadow
    vec4 state;    // saturation, press, dark, opaque
    vec4 region;   // source origin, snapshot extent
    vec4 extra;    // debug, max mip, leading reflection axis, flags (inactive=1, sidebar=2, slider=4, switch=8, capsule=16, media=32, arrow=64, TV panel=128, TV transport=256, TV menu=384, scroll edge=512, bottom=1024, dialog=2048, fade=4096, trailing sidebar=8192)
} m;
vec3 linearize(vec3 c) {
    return mix(c/12.92, pow((c+0.055)/1.055, vec3(2.4)), greaterThan(c,vec3(.04045)));
}
vec3 encode(vec3 v) {
    vec3 c=clamp(v,0.,1.);
    return mix(c*12.92, 1.055*pow(c, vec3(1./2.4))-.055, greaterThan(c,vec3(.0031308)));
}
bool sidebar() {return (int(m.extra.w) & 2) != 0;}
bool trailingSidebar() { return (int(m.extra.w) & 8192) != 0; }
float rect(vec2 p, vec4 r, float radius) {
    vec2 halfSize=r.zw*.5;
    if ((int(m.extra.w) & 384) == 128 && halfSize.x>halfSize.y) {
        // TV utility panel. Fit to the 34 px volume capsule's visible cap.
        vec2 radiusXY=vec2(min(halfSize.x,1.27014*halfSize.y),halfSize.y);
        vec2 q=max(vec2(0.),abs(p-r.xy-halfSize)-halfSize+radiusXY)/radiusXY;
        return halfSize.y*(pow(dot(pow(q,vec2(2.39159)),vec2(1.)),1./2.39159)-1.);
    }
    if ((int(m.extra.w) & 16) != 0) {
        float cap = min(halfSize.x, halfSize.y);
        return length(max(abs(p-r.xy-halfSize)-halfSize+cap,vec2(0)))-cap;
    }
    bool dialog=(int(m.extra.w)&2048)!=0;
    float rad=clamp((sidebar()||dialog)?radius:1.2464*radius,0.,min(halfSize.x,halfSize.y));
    float n=dialog?(m.state.z>.5?2.94154:3.32357):(sidebar()?2.1785:2.645);
    // The divider is straight all the way to the top and bottom edges.
    if(trailingSidebar() && p.x<r.x+halfSize.x) rad=0.;
    vec2 d=abs(p-r.xy-halfSize)-halfSize+rad;
    vec2 q=max(d,vec2(0));
    return pow(dot(pow(q,vec2(n)),vec2(1)),1./n)+min(max(d.x,d.y),0.)-rad;
}
bool popover() { return (int(m.extra.w)&64)!=0; }
float segmentDistance(vec2 p,vec2 a,vec2 b) {
    vec2 v=b-a;
    return length(p-a-v*clamp(dot(p-a,v)/max(dot(v,v),.0001),0.,1.));
}
// Replace the attachment interval with two sloping edges. The base is
// internal to the silhouette and must never receive a second rim.
float bubble(vec2 p,float body) {
    float w=m.secondary.z, depth=abs(m.secondary.w);
    float y=m.secondary.w>0. ? m.primary.y : m.primary.y+m.primary.w;
    vec2 q=vec2(p.x-m.secondary.x,(y-p.y)*sign(m.secondary.w));
    vec2 tip=vec2(m.secondary.y-m.secondary.x,depth);
    float sides=min(segmentDistance(q,vec2(-w,0),tip),segmentDistance(q,vec2(w,0),tip));
    if(q.y<0.) {
        if(abs(q.x)<w && q.y>-.5*m.primary.w && body<=0.) return -min(sides,.5*m.primary.w);
        return body;
    }
    float t=q.y/depth;
    if(t<=1. && abs(q.x-t*tip.x)<=w*(1.-t)) return -sides;
    return min(sides,body);
}
float sd(vec2 p) {
    float a=rect(p,m.primary,m.geometry.x);
    if(popover()) return bubble(p,a);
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
vec2 backdropPoint(vec2 p) {
    if(!sidebar() && m.extra.z>0.) p.x=m.extra.z+abs(p.x-m.extra.z);
    return p;
}
float saturationOf(vec3 c) {
    return max(max(c.r,c.g),c.b)-min(min(c.r,c.g),c.b);
}
// Both tracking controls sample the live level-zero backdrop. The amount
// of dispersion follows the bend and vanishes on the flat central ray.
vec3 splitRay(vec2 p,vec2 split) {
    vec3 ray=tap(p,0.);
    if(dot(split,split)>.000008) {
        ray.r=tap(p-split,0.).r;
        ray.b=tap(p+split,0.).b;
    }
    return encode(ray);
}
// Distance from a point to the finite painted capsule. A zero-length
// emitter is suppressed by the caller, even if its accent is saturated.
float railDistance(vec2 p) {
    float h=max(m.secondary.w,.001);
    float run=max(m.secondary.y-m.secondary.x,0.);
    float cap=min(.5*run,h);
    vec2 rel=p-vec2(clamp(p.x,m.secondary.x+cap,m.secondary.x+run-cap),m.secondary.z);
    return length(vec2(rel.x,max(abs(rel.y)-h+cap,0.)))-cap;
}
vec3 spillLight(vec3 light,vec3 env,float strength,float down) {
    return (light-env)*strength*(1.+max(down,0.));
}
// The accent carries into the ambient lobe even on the unfilled rail.
// The blue-red correction vanishes on achromatic media controls.
vec3 ambientLight(vec3 env,vec3 accent) {
    return mix(vec3(5.42,3.37,4.15),vec3(-30.5,-32.55,-31.54),smoothstep(.17,.93,Y(env)))
           +11.48*accent+(accent.b-accent.r)*vec3(0.,2.34,1.36);
}
float penumbra(vec2 q,vec2 halfSize,float radius,float offset,float width,float scale) {
    vec2 p=q-vec2(0.,offset*scale);
    float dist=length(p-clamp(p,radius-halfSize,halfSize-radius))-radius;
    return m.optics.w/(1.+exp(dist/(width*scale)));
}
// NSSwitch transmits an inset image of the whole 54 x 24 track (about
// 40.5 x 18). The 6 pt slider stripe retains its height. Both reveal the
// unmodified backdrop past the ends of the track. See the 25F84 hold probes.
vec3 thumbLens(vec2 p, bool toggle) {
    float lift=m.state.y, s=m.geometry.w;
    bool dark=m.state.z>.5;
    vec2 center=m.primary.xy+.5*m.primary.zw;
    vec2 q=p-center;
    float radius=.5*min(m.primary.z,m.primary.w);
    vec2 v=q-clamp(q,radius-.5*m.primary.zw,.5*m.primary.zw-radius);
    float d=length(v)-radius;
    float coverage=clamp(.5-d,0.,1.);
    vec3 base=tap(p,0.);
    vec2 halfSize=.5*m.primary.zw;
    vec3 behind;
    vec2 normal=v/max(length(v),.001);
    vec3 accent=vec3(m.geometry.yz,m.tint.a);
    float h=max(m.secondary.w,.001);
    float run=max(m.secondary.y-m.secondary.x,0.);
    float reach=max(railDistance(p),0.);
    float occupied=smoothstep(0.,h,run);
    float scatter=occupied*exp(-reach/max(.20*radius,.001));
    float escape=occupied*exp(-reach/max(.55*radius,.001));
    float radial=clamp(length(v)/max(radius,.001),0.,1.);
    if(toggle) {
        vec2 axis=vec2(m.secondary.w>0. ? .5*(m.secondary.x+m.secondary.y) : m.secondary.x,center.y);
        vec3 rail=encode(tap(axis,0.));
        float energy=smoothstep(.04,.42,length(rail-Y(rail)));
        // Interpolate the grouped dark-card and borderless desktop probes
        // using the unobscured backing just above the switch.
        float backing=Y(encode(tap(axis-vec2(0.,h+s),0.)));
        float grouped=dark ? 1.-smoothstep(28./255.,44./255.,backing) : 0.;
        vec3 baseRGB=encode(base);
        float baseChroma=max(max(baseRGB.r,baseRGB.g),baseRGB.b)-min(min(baseRGB.r,baseRGB.g),baseRGB.b);
        float overRail=smoothstep(.14,.42,baseChroma);
        // Three-part elevated glass shadow: tight perimeter contact occlusion,
        // near umbra beneath the raised capsule and downward-displaced penumbra.
        vec2 umbraPt=q-vec2(.35*s*lift,2.3*s*lift);
        float umbraDist=(length(umbraPt-clamp(umbraPt,radius-halfSize,halfSize-radius))-radius)/max(s,.001);
        float umbra=(dark?.34:.16)*m.optics.w/(1.+exp(umbraDist/1.55));
        vec2 dropPt=q-vec2(.45*s*lift,5.4*s*lift);
        float dropDist=(length(dropPt-clamp(dropPt,radius-halfSize,halfSize-radius))-radius)/max(s,.001);
        float drop=(dark?.25:.14)*m.optics.w/(1.+exp(dropDist/3.1));
        float contactSide=.55+.45*clamp(.5+.5*normal.y,0.,1.);
        float contact=(dark?.24:.09)*contactSide*m.optics.w/(1.+exp((d/max(s,.001))/.48));
        float shadowAlpha=clamp((umbra+drop+contact)*(1.-.28*overRail),0.,.78);
        vec3 spill=spillLight(rail,baseRGB,energy*escape,normal.y);
        float falloff=penumbra(q,halfSize,radius,8.23,3.13,s);
        vec3 ambient=ambientLight(baseRGB,accent)*falloff*(1.-overRail);
        vec3 exterior=mix(baseRGB+ambient/255.,baseRGB*(1.-shadowAlpha),grouped);
        behind=linearize(clamp(exterior+spill*(lift/255.),0.,1.));
        if(d>1.5*s+.5) return behind;
        // Paraxial 3/4 rail projection plus convex bevel refraction and RGB dispersion.
        vec2 paraxial=p+((p-axis)+2.*(axis-center))*(lift/3.);
        float nx2=normal.x*normal.x;
        float bend=lift*s*(7.4*pow(radial,7.4)+3.1*nx2*pow(radial,4.4));
        const float disp=.016;
        vec2 src=paraxial-normal*bend;
        vec3 sampleRGB=splitRay(src,-normal*(bend*disp));
        vec3 upSoft=encode(.35*tap(src-vec2(0.,1.*s),0.)+.4*tap(src-vec2(0.,2.2*s),0.)+.25*tap(src-vec2(0.,3.4*s),0.));
        vec3 dnSoft=encode(.6*tap(src+vec2(0.,.8*s),0.)+.4*tap(src+vec2(0.,1.6*s),0.));
        float lum=Y(sampleRGB);
        float chroma=max(max(sampleRGB.r,sampleRGB.g),sampleRGB.b)-min(min(sampleRGB.r,sampleRGB.g),sampleRGB.b);
        float isRail=smoothstep(.05,.40,chroma);
        float upRail=smoothstep(.05,.40,max(max(upSoft.r,upSoft.g),upSoft.b)-min(min(upSoft.r,upSoft.g),upSoft.b));
        float dnRail=smoothstep(.05,.40,max(max(dnSoft.r,dnSoft.g),dnSoft.b)-min(min(dnSoft.r,dnSoft.g),dnSoft.b));
        float dirSign=(center.x>=axis.x)?1.:-1.;
        float trail=clamp((-q.x*dirSign-4.*s)/max(m.primary.z*.42,1.),0.,1.);
        float capShade=pow(trail,1.5)*(0.35+0.65*radial*radial);
        // The overhanging lens shades the upper arc, including its curved
        // ends. Measure depth on the projected rail in the source plane.
        float depth=max(-railDistance(src),0.)/h;
        float top=smoothstep(.0,.62,(m.secondary.z-src.y)/h);
        float occlusion=.205*top*exp(-depth*2.8)*energy*occupied;
        float cushion=isRail*(mix(.07*(1.-upRail),occlusion,grouped)+.14*capShade);
        float lowerLip=isRail*(1.-dnRail)*.045;
        vec3 reflection=encode(tap(p-normal*(9.2*s*lift),0.));
        float colorful=smoothstep(.05,.42,length(reflection-Y(reflection)));
        vec3 transmitted;
        if(dark) {
            vec3 body=sampleRGB+mix(.081,.028,smoothstep(.16,.55,lum));
            // The grouped reference has a neutral outer wall and a
            // saturated transmitted band. Keep the enhancement local.
            body+=grouped*(.13*isRail*(sampleRGB-lum)-.032*nx2*(1.-isRail));
            float wallGlow=.024*pow(radial,3.5)*(1.-isRail);
            transmitted=body*(1.-cushion)+wallGlow+lowerLip;
        } else {
            vec3 neutralBody=(sampleRGB-238./255.)*.81+231./255.;
            vec3 railBody=(sampleRGB+vec3(.042,.047,.044))*(1.-.4*cushion);
            transmitted=mix(neutralBody,railBody,isRail);
        }
        transmitted+=.028*(reflection-sampleRGB)*(1.-isRail)*colorful;
        transmitted=mix(transmitted,rail,.035*energy*scatter*(1.-isRail)*pow(radial,3.));
        // Beer-Lambert meniscus absorption on the upper-left arc and Fresnel reflectance around the rim.
        float light=clamp(.5+.5*dot(normal,vec2(.58,.8146)),0.,1.);
        vec3 beer=pow(max(reflection,vec3(0.)),vec3(1.85))*(dark?.88:.96);
        vec3 litRefl=reflection*(dark?.72:.88)+vec3(dark?.06:.14);
        vec3 caustic=mix(beer,litRefl,dark?(.22+.78*light):(.42+.58*light));
        float upper=max(0.,-normal.y);
        float down=max(0.,normal.y);
        float specGlint=(dark?.11:.20)*pow(light,2.6);
        caustic=clamp(caustic+specGlint,0.,1.);
        vec3 meniscus=pow(max(baseRGB,vec3(0.)),vec3(2.15))*.84;
        caustic=mix(caustic,meniscus,.78*overRail*(1.-.38*upper*upper));
        vec3 neutralRim=dark?vec3(.24+.33*light):vec3(.67+.33*light);
        vec3 edge=mix(neutralRim,caustic,colorful);
        edge=mix(edge,accent,.16*energy*escape*(1.-colorful));
        float shift=(.45+.55/max(s,1.))*s*down*down*lift;
        coverage=clamp(.5-d+shift,0.,1.);
        float rimPx=max(1.15,.62*s)*(1.+.55*upper*upper);
        float rimT=clamp((d-.75*shift+rimPx+.45)/rimPx,0.,1.);
        float crest=pow(rimT,3.)*(1.-.78*nx2)*(1.-.75*overRail);
        // Preserve the thin, bright glint on a dark card. Desktop probes
        // show a darker upper facet and an accent return on neutral rails.
        vec3 topFacet=dark ? .29*accent+vec3(.04,.11,.05) : .215*accent+.60;
        vec3 lowerFacet=vec3(dark?.48:.85);
        vec3 silver=mix(topFacet,lowerFacet,light);
        vec3 tinted=mix(pow(reflection,vec3(1.65)),reflection,light);
        vec3 desktop=mix(silver,tinted,colorful)+(.13*down*down)*colorful;
        edge=mix(desktop,edge+.36*crest,grouped);
        edge=clamp(edge,0.,1.);
        vec3 layer=mix(transmitted,edge,.92*pow(rimT,1.35));
        if(m.state.w>.5) layer=m.tint.rgb;
        layer=mix(m.tint.rgb,layer,lift);
        return mix(behind,linearize(clamp(layer,0.,1.)),coverage);
    }
    // Exterior fits from tools/parameter-fitting/slider_shadow.py.
    // The control fades out its contact shadow as this one appears.
    float offset=dark?7.03:7.;
    float width=dark?3.254:3.357;
    float falloff=penumbra(q,halfSize,radius,offset,width,s);

    // Same measured penumbra shape as before. Resolve its RGB response
    // against the actual rail instead of baking in the pink reference.
    vec3 env=encode(base);
    vec3 ambient=ambientLight(env,accent);
    float contact=exp(-max(d,0.)/s)*max(normal.y,0.);
    // A small fraction escapes under the illuminated side of the capsule.
    vec3 spill=spillLight(accent,env,escape,normal.y);
    vec3 shadow=(ambient*falloff+lift*(spill-contact*env))/255.;
    behind=linearize(clamp(env+shadow,0.,1.));
    if(coverage<=0.) return behind;

    // Transmission follows the phase-shifted 8 pt registration bars.
    // Differential displacement is confined to the steep bevel. Sample
    // the live background so a flat field has no chromatic fringe.
    float lens=m.optics.y*s;
    float bend=lift*pow(radial,8.36868);
    vec2 source=p-normal*(lens*bend);
    vec3 sampleRGB=splitRay(source,bend>.02 ? normal*(.14*s*bend) : vec2(0.));
    float chroma=max(max(sampleRGB.r,sampleRGB.g),sampleRGB.b)
                -min(min(sampleRGB.r,sampleRGB.g),sampleRGB.b);
    float curve=pow(radial,4.);
    float neutral=dark?44./255.:238./255.;
    float measured=dark?64./255.:231./255.;
    // The stripe probes span a larger contrast range than the neutral
    // unfilled rail. Interpolate the two observed transfer slopes.
    float contrast=smoothstep(.12,.61,abs(Y(sampleRGB)-neutral));
    float gain=mix((dark?.792:.808)-.13908*curve,.853-.087*curve,contrast);
    vec3 body=(sampleRGB-neutral)*gain+measured;
    // Transmission decreases towards the sides and along both boundaries
    // of the refracted stripe. Retain the live ray through the flat center.
    float stripe=clamp(abs(source.y-m.secondary.z)/h,0.,1.);
    float loss=.09*stripe*stripe+.25*curve;
    vec3 pigment=mix(sampleRGB,vec3(1.),dark?.056:.072)+vec3(dark?0.:.02);
    pigment=mix(pigment,vec3(measured),loss);
    vec3 transmitted=mix(body,pigment,smoothstep(.05,.45,chroma));

    // Diffuse transport from the finite emitter. The direct image is
    // already present in the backdrop. Only its indirect light spreads.
    // The reflected ray approaches the rail at grazing incidence. Keep
    // the second image weak on the flat face and concentrate it at the lip.
    float grazing=smoothstep(-.68*s,-.14*s,d);
    vec3 reflection=encode(tap(p-normal*lens*mix(.84,1.,grazing),0.));
    float rim=clamp(.5+(d+s)/max(s,1.),0.,1.);
    float offRail=smoothstep(h-.6*s,h+.6*s,abs(p.y-m.secondary.z));
    float indirect=scatter*((dark?.11:.093)+.085*curve)*mix(.13,1.,offRail);
    transmitted=mix(transmitted,accent,indirect);
    transmitted=mix(transmitted,reflection,.051*curve*(1.-rim)*lift);

    // Directional grazing reflection. The upper/leading edge picks up
    // ambient accent, the opposite lobe returns a neutral highlight.
    float facing=dot(normal,vec2(.707107,.707107));
    float key=smoothstep(-.58,.44,facing);
    // On registration bars the upper and lower lobes follow the local
    // transmitted luminance in both appearances. On a colored ray, use
    // the appearance anchor to avoid counting the emitter twice.
    float room=mix(Y(sampleRGB),neutral,smoothstep(.05,.45,chroma));
    float daylight=clamp((room-.17)/.76,0.,1.);
    vec3 shade=mix(.29*accent+vec3(-.019,.018,.007),.215*accent+.61,daylight);
    vec3 shine=mix(vec3(mix(.42,.95,daylight)),reflection,.12);
    vec3 surface=mix(shade,shine,key);
    float reflectedChroma=length(reflection-Y(reflection));
    float returning=smoothstep(.04,.35,reflectedChroma);
    vec3 colored=mix(reflection,accent,.2);
    float side=abs(normal.x);
    float focusing=mix(.04+.85*pow(side,8.),.54+.32*side,grazing);
    // The leading facet is more saturated than the transmitted image.
    colored+=min(facing,0.)*.36*(vec3(1.)-colored)*colored;
    surface=mix(surface,colored,returning*focusing);
    // Grazing reflection also covers part of the antialiased fringe.
    float fringe=(1.-smoothstep(.12,.5,d))*grazing;
    coverage+=lift*(1.-coverage)*fringe*(1.-key)*(.65+.35*returning);
    surface+=vec3((dark?.03:.018)*normal.y*side);
    surface+=.09*(reflection-vec3(room))*(1.-returning);
    vec3 layer=mix(transmitted,surface,rim);
    if(m.state.w>.5) layer=m.tint.rgb;
    layer=mix(m.tint.rgb,layer,lift);
    return mix(behind,linearize(clamp(layer,0.,1.)),coverage);
}
// The active 25F84 overlay has two distinct responses. A covered object
// transmits locally. A nearby one contributes a much wider color field.
// See tools/parameter-fitting/sidebar_spill.py for the fitted coefficients.
vec3 encodedTap(vec2 p, float lod) {
    vec2 halfTexel = vec2(.5 * exp2(lod));
    vec2 extent = floor(m.region.zw / exp2(lod)) * exp2(lod);
    vec2 q = clamp(p - m.region.xy, halfTexel, max(halfTexel, extent - halfTexel));
    return textureLod(backdrop, q / vec2(textureSize(backdrop, 0)), lod).rgb;
}
vec3 sidebarTransfer(vec3 c, float gain, float saturation) {
    float grey = Y(c);
    return gain * grey + saturation * (c - grey);
}
vec3 sidebarLight(vec2 p, float s, float edge, bool dark, vec3 background) {
    // Fit the vertical response to an isolated 144 x 112 pt swatch.
    // Integrate the live coarse mip in a narrow strip along the divider.
    // The outer probe falls out of range between 72 and 96 pt on 25F84.
    float lod = min(m.extra.y, round(log2(32.*s)));
    float sigma = dark ? 142.76 : 143.22;
    float outward = trailingSidebar() ? -1. : 1.;
    float total = 0.;
    vec3 sum = vec3(0.), local = vec3(0.);
    for(int i = -7; i <= 7; ++i) {
        float dy = float(i) * 48.;
        float w = exp(-.5 * dy * dy / (sigma * sigma));
        float y = clamp(p.y + dy*s, m.primary.y, m.primary.y + m.primary.w);
        vec3 outer = encodedTap(vec2(edge + outward*76.*s, y), lod);
        vec3 near = encodedTap(vec2(edge + outward*22.*s, y), lod);
        // Broad return from content already underneath the glass.
        float inset = min(24.*s, m.primary.z);
        float left = m.primary.x + (trailingSidebar() ? inset : 0.);
        float right = m.primary.x + m.primary.z - (trailingSidebar() ? 0. : inset);
        vec2 inner = clamp(p.xx + vec2(-55.,55.)*s, left, right);
        local += .5*w*(encodedTap(vec2(inner.x,y), lod) + encodedTap(vec2(inner.y,y), lod));
        sum += w * (.84 * outer + .36 * near);
        total += w;
    }
    float distance = max(0., outward*(edge - p.x)/s);
    float decay = exp(-pow(distance / (dark ? 103.28 : 110.57), dark ? .948 : 1.071));
    vec3 incident = sum / total - 1.20 * background;
    vec3 ambient = local / total - background;
    return sidebarTransfer((1.12*decay)*incident + ambient,
                           dark ? .1194 : .04106, dark ? .2153 : .2863);
}
vec3 sidebarMaterial(vec2 p, vec2 delta, float s, float d, bool dark, bool opaque,
                     out vec3 transmitted, out float highlight) {
    vec3 background = vec3(dark ? 30./255. : 1.);
    vec3 neutral = vec3((dark ? 27. : 250.)/255.);
    float edge = trailingSidebar() ? m.primary.x : m.primary.x + m.primary.z;
    // Covered edges have a steep central transition with softer shoulders.
    // Keep the local transmission footprint inside the actual pane.
    float lod = clamp(round(log2(8.*s)), 0., m.extra.y);
    vec2 o = vec2(7.)*s;
    vec2 q = p + delta;
    vec2 hi = m.primary.xy + m.primary.zw - 8.*s;
    vec2 lo = min(hi, m.primary.xy + 8.*s);
    vec2 a = clamp(q - o, lo, hi), b = clamp(q + o, lo, hi);
    transmitted = opaque ? background : .25 * (encodedTap(a, lod) + encodedTap(b, lod)
                  + encodedTap(vec2(a.x,b.y), lod) + encodedTap(vec2(b.x,a.y), lod));
    if (!opaque) {
        float coreLod = max(lod - 1., 0.);
        vec3 core = encodedTap(clamp(q, lo, hi), coreLod);
        // Apply the existing glass dispersion to the local ray alone.
        // The broad reflected field and the flat interior remain unsplit.
        if (trailingSidebar() && dot(delta,delta) > .000008) {
            vec2 split = delta * (.14 / max(.01,abs(m.optics.y)));
            core.r = encodedTap(clamp(q + split,lo,hi), coreLod).r;
            core.b = encodedTap(clamp(q - split,lo,hi), coreLod).b;
        }
        transmitted = mix(transmitted, core, .33);
    }
    vec3 direct = transmitted - background;
    vec3 spill = vec3(0.);
    if (!opaque && m.extra.z > 0. && m.extra.z < edge + 96.*s)
        spill = sidebarLight(p, s, edge, dark, background);
    float occupied = max(max(abs(direct.r), abs(direct.g)), abs(direct.b));
    vec3 body = neutral + sidebarTransfer(direct, dark ? .23888 : .26256, dark ? .3907 : .3926)
                         + (1.-smoothstep(0., .9, occupied)) * spill;
    // Return colored light to the one-point lip. The inside shoulder is
    // visible on neutral backgrounds in both appearances.
    float lip = clamp(d+s+.5, 0., 1.);
    float shoulder = clamp(d+2.*s+.5, 0., 1.);
    highlight = ((dark ? 30. : 2.)*lip + (dark ? 1. : 3.)*shoulder)/255.;
    return body + highlight + lip * ((dark ? 3. : .7)*(1.-occupied)*spill +
                                     (dark ? .27 : -.12)*direct);
}
vec3 edgeFilter(vec2 p, float distancePt, float level) {
    float scale=m.geometry.w;
    float lod=clamp(round(log2(scale))+level,0.,m.extra.y);
    vec2 pad=vec2(.5*exp2(lod));
    vec2 lo=m.primary.xy+pad, hi=max(lo,m.primary.xy+m.primary.zw-pad);
    vec2 a=clamp(p-distancePt*scale,lo,hi), b=clamp(p+distancePt*scale,lo,hi);
    return .25*(encodedTap(a,lod)+encodedTap(b,lod)
               +encodedTap(vec2(a.x,b.y),lod)+encodedTap(vec2(b.x,a.y),lod));
}

// 25F84 top scroll edge. Fit in display code values, using black/white
// columns for the transfer and four stripe frequencies for the spatial response.
vec3 scrollEdge(vec2 p) {
    float s=m.geometry.w;
    // Mirror the depth coordinate only. The source image stays upright.
    float depth=(int(m.extra.w)&1024)!=0 ? m.primary.y-p.y : p.y-m.primary.y-m.primary.w;
    float y=depth/s+28.;
    // Grow the footprint continuously from a single pixel. Couple the
    // fine kernel's radius and its mip contribution so even at 2x it
    // converges to the exact source texel at the document end.
    vec3 src=encodedTap(p,0.);
    float focus=(1.-smoothstep(12.,28.,y))/(1.+exp((y-9.)/2.));
    float radius=sqrt(focus);
    vec3 fine=edgeFilter(p,.5*radius,0.);
    vec3 wide=mix(edgeFilter(p,3.2,2.),edgeFilter(p,1.,1.),.29);
    float spread=.70/(1.+exp((y+1.7)/6.8));
    vec3 filtered=mix(mix(src,fine,radius),wide,spread*focus);
    bool dark=m.state.z>.5;
    vec2 full=dark?vec2(28.05,73.50):vec2(221.34,255.);
    vec2 center=dark?vec2(-4.38,-1.05):vec2(1.57);
    vec2 width=dark?vec2(14.35,17.85):vec2(18.05);
    vec2 skew=dark?vec2(.134,-.023):vec2(.097);
    vec2 tail=dark?vec2(.058,.079):vec2(.150);
    vec2 t=(y-center)/width;
    vec2 response=.5-.5*tanh(t+t*t*(skew+t*tail));
    // The fit is asymptotic. Bring its remaining contrast and tint to zero
    // with zero slope before the 28 pt backdrop scissor ends.
    response*=1.-smoothstep(dark?23.:21.,28.,y);
    // Attenuate detail relative to the actual document paper. A uniform
    // canvas must survive every row unchanged, including non-white themes.
    // Normalize each measured endpoint by its distance to the probe paper
    // (30 in dark, 255 in light) instead of adding a second tinted layer.
    vec3 paper=m.tint.rgb;
    if (sidebar()) {
        // A translucent sidebar has no single paper color. Estimate its
        // local tint from the unobstructed gutters on this scanline.
        float left=m.primary.x+2.*s, right=m.primary.x+m.primary.z-2.*s;
        vec3 a=encodedTap(vec2(left,p.y),0.);
        vec3 b=encodedTap(vec2(right,p.y),0.);
        // A sliding pane can carry a gutter off the framebuffer. Clamping
        // that tap to the first visible column would streak ink across a row.
        float tX=clamp((p.x-left)/max(right-left,1.),0.,1.);
        if (left<m.region.x+.5) tX=1.;
        if (right>m.region.x+m.region.z-.5) tX=0.;
        paper=mix(a,b,tX);
    }
    vec3 delta=filtered-paper;
    vec3 low=vec3(full.x*response.x/255.);
    vec3 high=low;
    if (dark) {
        low=(vec3(full.x)-vec3(0.,0.,2.))*response.x/30.;
        high=(vec3(255.-full.y)+vec3(0.,0.,1.))*response.y/(255.-30.);
    }
    vec3 result=paper+min(delta,vec3(0.))*(1.-low)+max(delta,vec3(0.))*(1.-high);
    return sidebar()?mix(src,result,smoothstep(0.,1.,m.tint.a)):result;
}
// SwiftUI alert / confirmationDialog, 25F84. The scene has already
// received the host veil. Fit encoded neutral and chromatic response
// separately. The reference bands retain a narrow core and a soft tail.
vec3 dialogGather(vec2 p, float radius, float lod) {
    vec3 result=vec3(0.);
    for(int i=-1;i<=1;i++) {
        vec2 q=p+vec2(0.,radius*float(i));
        vec2 v=vec2(radius,0.);
        result+=(i==0?.125:.0625)*(encodedTap(q-v,lod)
                  +2.*encodedTap(q,lod)+encodedTap(q+v,lod));
    }
    return result;
}
vec3 dialogSurface(vec2 p) {
    float s=m.geometry.w;
    float d=rect(p,m.primary,m.geometry.x);
    bool dark=m.state.z>.5;
    vec3 src=encodedTap(p,0.);
    float cover=clamp(.5-d,0.,1.);
    if (cover<1.) {
        float shadowDist=rect(p-vec2(0.,14.*s),m.primary,m.geometry.x)/s;
        float shade=m.optics.w*(1.-smoothstep(-32.,35.,shadowDist));
        float keyline=clamp(.5-d+s,0.,1.)*(dark?1.:.15);
        src*=(1.-shade)*(1.-keyline);
        if(cover==0.) return src;
    }
    vec3 body=dark?vec3(26./255.):vec3(220./255.);
    if(m.state.w<.5) {
        // At ±80 pt from center, the stripe boundaries shift ~8 pt
        // outward 2.5 pt inside the rim. The central boundary stays fixed.
        vec2 local=p-m.primary.xy-.5*m.primary.zw;
        float bend=.145*pow(clamp(1.+d/(18.*s),0.,1.),2.5);
        vec2 ray=p-local*bend;
        // A 5 pt core and a wide 1:2:1 gather on the coarse mip.
        float lod=clamp(log2(8.*s)-.5*(1.-smoothstep(0.,18.*s,-d)),0.,m.extra.y);
        vec2 stepUV=vec2(3.4*s,0.);
        vec3 core=.25*(encodedTap(ray+stepUV.xy+stepUV.yx,lod)
                      +encodedTap(ray+stepUV.xy-stepUV.yx,lod)
                      +encodedTap(ray-stepUV.xy+stepUV.yx,lod)
                      +encodedTap(ray-stepUV.xy-stepUV.yx,lod));
        vec3 wide=dialogGather(ray,52.*s,m.extra.y);
        vec3 c=mix(core,wide,.26);
        float sat=saturationOf(c);
        if(dark) {
            body=vec3(17.89,18.98,18.98)/255.
                +c.r*vec3(.47622,-.02639,-.06020)
                +c.g*vec3(-.16688,.36026,-.10525)
                +c.b*vec3(.04336,.00930,.50576)
                +sat*vec3(.07495,-.00234,-.05300);
        } else {
            body=vec3(189.32,189.49,189.75)/255.
                +c.r*vec3(.41825,-.05223,-.05316)
                +c.g*vec3(-.17684,.31838,-.13174)
                +c.b*vec3(.00340,-.02304,.42507)
                +sat*vec3(.05858,-.00963,-.03493);
        }
    }
    // Outer keyline and the single bright inside pixel have distinct silhouettes.
    float rim=clamp(.5+d+m.optics.z*s,0.,1.);
    if (!dark)
        body=mix(body,vec3(1.),.10*clamp(.5+d+2.*s,0.,1.));
    body=mix(body,vec3(1.),rim*(dark?.32:.52));
    return mix(src,body,cover);
}

void main() {
    vec2 p=gl_FragCoord.xy;
    int profile=int(m.extra.w);
    if((profile&4096)!=0) {
        // Restore the pre-dialog pixels once over the whole composited group.
        color=vec4(encodedTap(p,0.),m.tint.a);
        return;
    }
    if((profile&2048)!=0) {
        color=vec4(dialogSurface(p),1.);
        return;
    }
    if((profile&512)!=0) {
        color=vec4(scrollEdge(p),1.);
        return;
    }
    if((profile&12)!=0) {
        color=vec4(encode(thumbLens(p,(profile&8)!=0)),1.);
        return;
    }
    float s=m.geometry.w, press=m.state.y;
    float d=sd(p)-s*press;
    float coverage=clamp(.5-d,0.,1.);
    float thickness=1.+.25*press;
    float band=s*abs(m.optics.y)*thickness;
    float slope=pow(clamp(1.+d/max(.01,.53975*band),0.,1.),3.83632);
    vec2 direction=warp(m.primary,m.geometry.x,p);
    if(sidebar() && abs(d)<band) {
        // At a straight edge the refracted ray is perpendicular to the rim.
        vec2 offset = p - m.primary.xy - .5*m.primary.zw;
        vec2 normal = sign(offset)*max(abs(offset)-.5*m.primary.zw+m.geometry.x, vec2(0.));
        if (trailingSidebar() && offset.x < 0.) {
            vec2 face = abs(offset) - .5*m.primary.zw;
            normal = face.x > face.y ? vec2(-1.,0.) : vec2(0.,sign(offset.y));
        }
        if (length(normal)>0.) direction = -normalize(normal);
    }
    if(popover() && abs(d)<2.*s) {
        vec2 dx=vec2(.5*s,0.);
        vec2 grad=vec2(sd(p+dx)-sd(p-dx),sd(p+dx.yx)-sd(p-dx.yx));
        direction=-grad/max(length(grad),.0001);
    } else if(!popover() && m.secondary.z>0.) {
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
    bool media=(profile&32)!=0;
    bool opaque=m.state.w>.5;
    vec3 env=encode(base);
    // The native dark probe reduces the shadow amplitude by about half.
    float darkness=inactive?0.:m.optics.w*(dark?.535:1.);
    float sh=sd(p-vec2(0.,8.*s*thickness));
    float contrast=opaque ? 0. : abs(Y(env)-Y(pigmentSample(p,lod)));
    float sigma=(dark?17.:17.157)*s*thickness;
    float shadow=darkness*(1.+contrast)/(1.+exp(1.70*sh/sigma));
    // The red and blue calibration planes retain more light in shadow.
    // A nearby colored feature also contributes a faint, localized return.
    vec3 shadowed=env*(1.-clamp(shadow,0.,1.));
    if(!opaque && !inactive && shadow>0. && d>=-.5 && d<sigma) {
        vec2 probe=backdropPoint(p+direction*(max(d,0.)+min(radius,band)));
        vec3 incoming=encode(tap(probe,lod));
        float spill=shadow*(1.-smoothstep(0.,sigma,d))*saturationOf(incoming);
        shadowed+=spillLight(incoming,env,.06*spill,-direction.y);
        shadowed+=env*(.24*shadow*saturationOf(env));
    }
    if (coverage==0. && debug==0) {
        color=vec4(shadowed,1.);
        return;
    }
    if(sidebar() && !inactive) {
        float highlight;
        vec3 transmitted;
        vec3 plate = sidebarMaterial(p, delta, s, d, dark, opaque, transmitted, highlight);
        vec3 result = mix(linearize(shadowed), linearize(clamp(plate, 0., 1.)), coverage);
        if(debug==1) result=base;
        if(debug==2) result=vec3(coverage);
        if(debug==3) result=vec3(.5+.5*delta/max(1.,band),0.);
        if(debug==4) result=linearize(transmitted);
        if(debug==5) result=vec3(highlight*coverage);
        color=vec4(encode(result),1.);
        return;
    }
    // Extend the detail pane without mirroring the shadow or the destination.
    // Sample the same live color attachment as other glass draws.
    vec2 source=backdropPoint(p+delta);
    vec3 fine=pigmentSample(source,lod);
    // Only the refracting band needs the two additional channel taps.
    if(!opaque && !inactive && slope>.02 && band>0.) {
        vec2 split=direction*(.14*s*slope*sign(m.optics.y));
        fine.r=encode(tap(backdropPoint(p+delta+split),round(lod))).r;
        fine.b=encode(tap(backdropPoint(p+delta-split),round(lod))).b;
    }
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
    if(inactive) {
        float neutral = dark ? 33.+66.*lum : 172.+75.*lum;
        float chroma = dark ? 166.627 : 166.794;
        layer=(vec3(neutral)+chroma*(m.state.x/1.94)*(soft-lum))/255.;
    }
    // A popover has a distinct measured neutral transfer and no external
    // shadow. Its arrow and body sample the same live attachment.
    if(popover() && dark) layer+=vec3(.004);
    vec2 rel=(p-m.primary.xy)/m.primary.zw;
    float rim=inactive?0.:clamp(d+s*m.optics.z+.55,0.,1.)*min(1.,m.optics.z*s);
    float highlight=rim*(dark?.096+.043*lum:.145-.12*lum);
    highlight*=1.+.5*(.5-rel.x)*(.5-rel.y);
    vec3 chroma=soft-lum;
    // Saturated dark rims return much less of the dominant channel
    // than a linear chroma boost predicts (25F84 red and blue probes).
    vec3 weight=dark ? mix(vec3(.60),vec3(.08),smoothstep(vec3(.20),vec3(.78),chroma))
                     : vec3(.14*(1.-saturationOf(soft)));
    vec3 reflected=weight*chroma;
    if(rim>0. && !opaque && band>0.) {
        // Follow the local inward direction even on a merged silhouette.
        // Sample at a shorter path than transmission, keeping uniform
        // backdrops neutral and returning local light to the curved lip.
        vec3 bounce=encode(tap(backdropPoint(p+.5*delta),lod));
        float facing=.5+.5*dot(-direction,vec2(.707107));
        float glint=facing*facing;
        reflected+=mix(.09,.24,glint)*(bounce-soft);
        highlight*=1.+(.12*saturationOf(bounce)+press*.22)*(glint-.375);
    }
    if(popover()) {
        float lip=clamp(d+s+.5,0.,1.);
        highlight=inactive?0.:lip*(dark?24./255.:8./255.);
    }
    if(media) {
        // WebKit 856 pt probe: #2a3f55 -> #32465b over the dimmed frame.
        layer=mix(soft,vec3(1.),.037+.13*press);
        if ((profile & 384) == 384) {
            // Dark playback menus retain a faint, scattered image of the rail.
            layer=vec3(17./255.)+.22*soft;
            highlight=rim*(.275+.06*(.5-rel.y));
        } else if ((profile & 384) != 0) {
            // Black-frame samples from the TV volume crop and Mac playback guide.
            // Keep the live refracted scene, with less lift over bright footage.
            bool panel=(profile&128)!=0;
            float floorValue=(panel?80.:19.)/255.;
            layer=soft*(panel?.38:.76)+floorValue+.13*press;
            float lip=clamp(d+s+.5,0.,1.);
            float shoulder=clamp(d+2.*s+.5,0.,1.);
            if (panel) {
                lip=pow(lip,3.69466);
                coverage=pow(coverage,1.44192);
            }
            // Brightest at the diagonal poles, subdued on the opposite arcs.
            vec2 normal = (rel-.5)*2.;
            float pole = clamp(2.*normal.x*normal.y,-1.,1.);
            float crest = 20. + min(pole,0.)*20. + max(pole,0.)*5.;
            highlight=(panel?(32.*lip+2.*shoulder):crest*lip)/255.;
        }
        coverage*=m.tint.a;
    }
    if(opaque) {
        layer=dark?vec3(.11):vec3(.99);
        reflected=vec3(0.);
        highlight=rim*(dark?.096:.025);
    }
    layer=linearize(clamp(layer+highlight+rim*reflected+(media?0.:.08*press),0.,1.));
    if(!media) layer=mix(layer,linearize(m.tint.rgb),m.tint.a);
    vec3 outRGB=mix(under,layer,coverage);
    if(debug==1) outRGB=base;
    if(debug==2) outRGB=vec3(coverage);
    if(debug==3) outRGB=vec3(.5+.5*delta/max(1.,band),0.);
    if(debug==4) outRGB=linearize(soft);
    if(debug==5) outRGB=vec3(highlight*coverage);
    color=vec4(encode(outRGB),1.);
}
