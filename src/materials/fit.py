"""Fit optical probes at 1x. Depends on NumPy, SciPy and Pillow from visual tests."""
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.optimize import least_squares

def read(t,mode=''):
    return np.asarray(Image.open(Path('reference/screenshots') / mode / 'optics' / t / 'glass.png'), dtype=float)[:,:,:3]

def geometry(mode):
    black = read('black')[:,:,0]
    y,x = np.indices(black.shape) + .5
    x -= 160
    y -= 80
    def sdf(v):
        r,n = v
        a = abs(x)-100+r
        b = abs(y)-36+r
        return np.power(np.maximum(0.,a)**n+np.maximum(0.,b)**n,1/n)+np.minimum(0,np.maximum(a,b))-r
    # Edge pixels approach ~205 on pure black. Estimate corner shape by
    # minimizing residuals in the antialias fringe.
    edge = (black<165)&(black>0)&(abs(sdf([24,2]))<3)
    result = least_squares(lambda p: (sdf(p)-.5+black/205)[edge],[24,2],bounds=([10,1.5],[36,5]))
    print("Rounded-rect corner radius, exponent",result.x)
    white = read('white',mode)[:,:,0]
    def shadow(v):
        dy,sigma,alpha=v
        from scipy.ndimage import gaussian_filter
        a=np.clip(.5-sdf(result.x),0.,1.)
        return 255-255*alpha*gaussian_filter(np.roll(a,int(round(dy)),axis=0),sigma,mode='constant')
    outside = sdf(result.x) > 1
    for dy in [6,7,8,9]:
        fit = least_squares(lambda p:(shadow([dy,*p])-white)[outside],[18,.1])
        print("Shadow y-offset, sigma, alpha, RMS",dy,fit.x,np.sqrt(np.mean(fit.fun**2)))

def fit_lens():
    rg = read('rg')
    black=read('black')[:,:,0]
    horizontal=read('gradient')[:,:,0]
    vertical=read('vertical')[:,:,0]
    pattern=read('checker')[:,:,0]
    y,x = np.indices(horizontal.shape)+.5
    a=abs(x-160)-70.086
    b=abs(y-80)-6.086
    d=29.914-(np.maximum(a,0)**2.645+np.maximum(b,0)**2.645)**(1/2.645)-np.minimum(0,np.maximum(a,b))
    valid = (d>=1.49)&(d<=21)
    x,y,d,a,b=x[valid],y[valid],d[valid],a[valid],b[valid]
    chroma = np.stack([rg[:,:,0]-rg[:,:,2],rg[:,:,1]-rg[:,:,2]],axis=-1)[valid]
    gray = np.stack([horizontal-black,vertical-black],axis=-1)[valid]
    # Joint fit to color ramps, luminance ramps and checkerboard edges.
    def residual(par):
        amp,depth,exponent,fx,fy,r=par
        u=np.maximum(0,a+r-29.914)
        v=np.maximum(0,b+r-29.914)
        dx = fx*(160-x)/100-np.sign(x-160)*(1-fx)*u/np.maximum(.001,np.hypot(u,v))
        dy = fy*(80-y)/36-np.sign(y-80)*(1-fy)*v/np.maximum(.001,np.hypot(u,v))
        xx=dx
        yy=dy
        q=amp*np.maximum(0,1-d/depth)**exponent/np.maximum(.001,np.hypot(xx,yy))
        pos=np.stack([x+xx*q,y+yy*q],axis=-1)
        uv=(pos-.5)/[319,159]
        values = [((chroma-uv*151)).ravel(), ((gray-uv*78)).ravel()]
        # Observed transitions span ~4 px at center. Infer lensing via edge phases.
        parity = np.clip((8-np.abs(pos%32-8))*0.5,-1,1)
        prediction = 212+22*np.prod(parity,axis=-1)
        values.append((prediction-pattern[valid])*.43)
        return np.concatenate(values)
    model = least_squares(residual,[45,22,4,.46,.77,26],bounds=([24,16,2,0,0,15],[55,40,8,1,1,36]),loss='soft_l1',max_nfev=60)
    print('amp,depth,exponent,fx,fy,r',model.x)

def solids():
    for mode in ['', 'dark']:
        for probe in ['black','grey','white','red','blue','stripes']:
            c = read(probe,mode)
            print(mode,probe, 'center', c[80,150], 'top edge',c[44,150], 'inner edge',c[45,150])
if __name__ == '__main__':
    geometry("")
    geometry("dark")
    fit_lens()
    solids()
