"""Measure the active pink switch at each AppKit control size on 25F84."""
import json
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2] / 'reference/screenshots'
for size in ('mini','small','regular','large','extraLarge'):
    folder = root if size=='regular' else root/size
    metadata = json.loads((folder/'toggle.json').read_text())
    r,g,b = np.asarray(Image.open(folder/'toggle.png').convert('RGB'), dtype=int).transpose(2,0,1)
    # Half contrast of pink track against neutral surround, then white
    # against pink. Use the centerlines to exclude rounded corners.
    yy,xx = np.where(r-g > 80)
    x,y = xx.min(), yy.min()
    w,h = xx.max()+1-x, yy.max()+1-y
    col = np.flatnonzero(g[y+h//2,x:x+w] > (255+76)/2)
    row = np.flatnonzero(g[y:y+h,x+(col[0]+col[-1])//2] > (255+76)/2)
    print(size, metadata['frame'], 'track', w, h, 'thumb', len(col),len(row),
          'inset', w-1-col[-1],row[0])
