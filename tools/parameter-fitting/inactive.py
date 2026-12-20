"""Fit inactive glass color and central checker modulation independently of photos."""
from pathlib import Path
from PIL import Image
import numpy as np
root = Path(__file__).resolve().parents[2]/'reference/screenshots/inactive'
for appearance in ('light','dark'):
    folder = root/('dark' if appearance=='dark' else '')/'optics'
    def read(sample):
        return np.asarray(Image.open(folder/sample/'glass.png').convert('RGB'),float)
    base, white = [read(name)[80,150,0] for name in ('black','white')]
    y,x=np.mgrid[74:86,90:230]
    design=np.stack([np.ones(x.size),x.ravel()/319,y.ravel()/159],axis=1)
    _,column,row=np.linalg.lstsq(design,read('rg')[y,x].reshape(-1,3),rcond=None)[0]
    chroma=((column[0]-column[1])+(row[1]-row[0]))/2
    blue=np.array([68,136,204])
    lum=blue@[.2126,.7152,.0722]
    contrast=((238-lum)*(white-base)+chroma*(lum-blue[0]))/255
    sample=read('checker')[68:92,90:230,0]
    span=np.diff(np.percentile(sample,[5,95]))[0]
    # In the checker centers, the four diagonal taps average both tones equally.
    weight=span/contrast
    print(appearance, 'base',base,'white',white,'chroma',chroma,'checker',span,'fine fraction',weight)
    for name in ('white','grey','black'):
        field=read(name)
        print(name,'exterior range below',np.ptp(field[116:]),'rim and center',field[44,150],field[80,150])
