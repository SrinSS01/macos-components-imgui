#version 450
layout(binding=0) uniform sampler2D backdrop; // UNORM mips of encoded backdrop, see the stripe probes
layout(location=0) out vec4 color;
layout(push_constant) uniform Material {
    vec4 primary, secondary, tint;
    vec4 geometry; // radii, union smoothing distance, scale
    vec4 optics;   // scatter, displacement, rim width, shadow
    vec4 state;    // saturation, press, dark, opaque
    vec4 region;   // source origin, snapshot extent
    vec4 extra;    // debug, max mip, leading reflection axis, flags (inactive=1, sidebar=2, slider=4, switch=8, capsule=16, media=32)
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
    if ((int(m.extra.w) & 16) != 0) {
        float cap = min(halfSize.x, halfSize.y);
        return length(max(abs(p-r.xy-halfSize)-halfSize+cap,vec2(0)))-cap;
    }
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
    // Raised halo from the exterior RGB fits in tools/parameter-fitting/thumb.py.
    // The control fades out its contact shadow as this one appears.
    float offset=toggle?(dark?8.2684:8.1996):(dark?7.1703:7.1194);
    float width=toggle?(dark?3.1107:3.1560):(dark?3.1814:3.2274);
    vec2 shadowPt=q-vec2(0.,offset*s);
    vec2 halfSize=.5*m.primary.zw;
    float dist=length(shadowPt-clamp(shadowPt,radius-halfSize,halfSize-radius))-radius;
    float falloff=m.optics.w/(1.+exp(dist/(width*s)));
    vec3 halo=toggle ? (dark?vec3(15.90,6.93,10.87):vec3(-19.83,-28.94,-24.71))
                     : (dark?vec3(16.45,7.13,11.18):vec3(-20.50,-29.87,-25.50));
    vec3 behind=linearize(clamp(encode(base)+halo*(falloff/255.),0.,1.));
    vec2 normal=v/max(length(v),.001);
    vec2 axis=vec2(m.secondary.x,center.y);
    float radial=clamp(length(v)/max(radius,.001),0.,1.);
    if(toggle) {
        float dPt=d/max(s,.001);
        vec3 baseRGB=encode(base);
        float baseChroma=max(max(baseRGB.r,baseRGB.g),baseRGB.b)-min(min(baseRGB.r,baseRGB.g),baseRGB.b);
        float overRail=smoothstep(.14,.42,baseChroma);
        if(dark) {
            float ao=.045*overRail*exp(-max(dPt,0.)/1.4);
            behind=linearize(clamp(baseRGB*(1.-ao)+halo*(falloff/255.)*(1.-.85*overRail),0.,1.));
        }
        if(d>1.5*s+.5) return behind;
        // Paraxial 3/4 rail projection plus convex bevel refraction and RGB dispersion.
        vec2 paraxial=p+((p-axis)+2.*(axis-center))*(lift/3.);
        float nx2=normal.x*normal.x;
        float bend=lift*s*(7.4*pow(radial,7.4)+3.1*nx2*pow(radial,4.4));
        const float disp=.016;
        vec2 src=paraxial-normal*bend;
        vec3 sampleRGB=vec3(
            encode(tap(paraxial-normal*(bend*(1.-disp)),0.)).r,
            encode(tap(src,0.)).g,
            encode(tap(paraxial-normal*(bend*(1.+disp)),0.)).b);
        vec3 upSoft=encode(.35*tap(src-vec2(0.,.9*s),0.)+.4*tap(src-vec2(0.,1.9*s),0.)+.25*tap(src-vec2(0.,3.*s),0.));
        vec3 dnSoft=encode(.6*tap(src+vec2(0.,.8*s),0.)+.4*tap(src+vec2(0.,1.6*s),0.));
        float lum=Y(sampleRGB);
        float chroma=max(max(sampleRGB.r,sampleRGB.g),sampleRGB.b)-min(min(sampleRGB.r,sampleRGB.g),sampleRGB.b);
        float isRail=smoothstep(.05,.40,chroma);
        float upRail=smoothstep(.05,.40,max(max(upSoft.r,upSoft.g),upSoft.b)-min(min(upSoft.r,upSoft.g),upSoft.b));
        float dnRail=smoothstep(.05,.40,max(max(dnSoft.r,dnSoft.g),dnSoft.b)-min(min(dnSoft.r,dnSoft.g),dnSoft.b));
        float dirSign=(center.x>=axis.x)?1.:-1.;
        float capShade=clamp(-q.x*dirSign/max(m.primary.z*.5,1.),0.,1.)*radial*radial;
        float cushion=isRail*(.085*(1.-upRail)+.055*capShade);
        float lowerLip=isRail*(1.-dnRail)*.045;
        vec3 reflection=encode(tap(p-normal*(9.2*s*lift),0.));
        float colorful=smoothstep(.05,.42,length(reflection-Y(reflection)));
        vec3 transmitted;
        if(dark) {
            vec3 body=sampleRGB+mix(.081,.028,smoothstep(.16,.55,lum));
            float wallGlow=.024*pow(radial,3.5)*(1.-isRail);
            transmitted=body*(1.-cushion)+wallGlow+lowerLip;
        } else {
            vec3 neutralBody=(sampleRGB-238./255.)*.81+231./255.;
            vec3 railBody=sampleRGB+vec3(.042,.047,.044);
            transmitted=mix(neutralBody,railBody,isRail);
        }
        transmitted+=.028*(reflection-sampleRGB)*(1.-isRail)*colorful;
        // Beer-Lambert meniscus absorption on the upper-left arc and Fresnel glint on the lower-right arc.
        float light=clamp(.5+.5*dot(normal,vec2(.58,.8146)),0.,1.);
        vec3 beer=pow(max(reflection,vec3(0.)),vec3(1.82));
        vec3 litRefl=mix(reflection,vec3(1.),dark?.12:.28);
        vec3 caustic=mix(litRefl,beer,(1.-light)*(dark?.92:.58));
        float upper=max(0.,-normal.y);
        float down=max(0.,normal.y);
        float specGlint=(dark?.17:.26)*pow(light,2.4);
        caustic=clamp(caustic+specGlint,0.,1.);
        vec3 meniscus=pow(max(baseRGB,vec3(0.)),vec3(2.15))*.84;
        caustic=mix(caustic,meniscus,.76*overRail*(1.-.4*upper*upper));
        vec3 neutralRim=dark?vec3(.24+.33*light):vec3(.67+.33*light);
        vec3 edge=mix(neutralRim,caustic,colorful);
        float shift=(.45+.55/max(s,1.))*s*down*down*lift;
        coverage=clamp(.5-d+shift,0.,1.);
        float rimPx=max(1.15,.62*s)*(1.+.60*upper*upper);
        float rimT=clamp((d-.75*shift+rimPx+.45)/rimPx,0.,1.);
        vec3 layer=mix(transmitted,edge,.91*pow(rimT,1.35));
        if(m.state.w>.5) layer=m.tint.rgb;
        layer=mix(m.tint.rgb,layer,lift);
        return mix(behind,linearize(clamp(layer,0.,1.)),coverage);
    }
    if(d>1.5*s+.5) return behind;
    // The inset rail center lies halfway from the rail to the thumb.
    // Undo that translation and the 3/4 projection to find the source.
    vec2 source=p;
    // Fit to the displacement of shifted 8 pt registration bars. Near
    // the center transmission is straight. At the curved boundary the
    // sample turns inward far enough to wrap the rail around the cap.
    float lens=m.optics.y*s;
    source-=normal*(lift*lens*pow(radial,8.36868));
    vec3 sampleRGB=encode(tap(source,0.));
    float lum=Y(sampleRGB);
    float chroma=max(max(sampleRGB.r,sampleRGB.g),sampleRGB.b)-min(min(sampleRGB.r,sampleRGB.g),sampleRGB.b);
    vec3 transmitted=dark ? sampleRGB+mix(.082,.031,smoothstep(.16,.55,lum))
                          : sampleRGB+mix(-.009,.040,smoothstep(0.,.45,chroma));
    // At the rim the rail reappears in a narrow reflected band. Sample
    // inward along the capsule normal, separately from the transmitted ray.
    vec3 reflection=encode(tap(p-normal*lens,0.));
    float colorful=smoothstep(.05,.45,length(reflection-Y(reflection)));
    float light=.5+.5*dot(normal,vec2(.707107,.707107));
    vec3 edge=mix(vec3(.35,.18,.24),vec3(.54,.58,.60),light);
    if(!dark) edge=mix(vec3(.66,.5,.60),vec3(1.),light);
    edge=mix(edge,reflection+(light-.5)*vec3(.03,.30,.18),colorful);
    float rim=clamp(d+s+.5,0.,1.);
    // Independent, less focused reflected ray at the perimeter. Keep
    // both rays live for neutral controls over video as well as accents.
    // Neutral fit anchored to the flat probe. Reduce contrast near
    // the sides, while preserving chromatic rails and their highlights.
    float curve=pow(radial,4.);
    float gain=(dark?.792:.808)-.13908*curve;
    float neutral=dark?44./255.:238./255.;
    float measured=dark?64./255.:231./255.;
    vec3 body=(sampleRGB-neutral)*gain+measured;
    vec3 pigment=mix(sampleRGB,vec3(1.),dark?.056:.08);
    if(dark) pigment-=vec3(3.)/255.;
    transmitted=mix(body,pigment,smoothstep(.05,.45,chroma));
    // A second image of the rail spreads along the curve. Bend it
    // independently of the primary ray and soften the specular fringe.
    float reflectedWeight=curve*(1.-rim)*lift;
    transmitted=mix(transmitted,reflection,.13908*reflectedWeight);
    float glint=light*light;
    edge=mix(reflection,sampleRGB,.35)+vec3((glint-.4)*.28);
    edge=mix(edge,transmitted,dark?.25:.16);
    vec3 layer=mix(transmitted,edge,rim*.9);
    if(m.state.w>.5) layer=m.tint.rgb;
    // The measured transition curve is fitted in display bytes.
    layer=mix(m.tint.rgb,layer,lift);
    return mix(behind,linearize(clamp(layer,0.,1.)),coverage);
}
void main() {
    vec2 p=gl_FragCoord.xy;
    int profile=int(m.extra.w);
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
    if ((profile&32)!=0) {
        // WebKit 856 pt probe: #2a3f55 -> #32465b over the dimmed frame.
        // Keep the transmitted movie chroma, with a slight white veil.
        layer=linearize(mix(soft,vec3(1.),.037+.13*press)+highlight);
        coverage*=m.tint.a;
    } else layer=mix(layer,linearize(m.tint.rgb),m.tint.a);
    vec3 outRGB=mix(under,layer,coverage);
    if(debug==1) outRGB=base;
    if(debug==2) outRGB=vec3(coverage);
    if(debug==3) outRGB=vec3(.5+.5*delta/max(1.,band),0.);
    if(debug==4) outRGB=linearize(soft);
    if(debug==5) outRGB=vec3(highlight*coverage);
    color=vec4(encode(outRGB),1.);
}
