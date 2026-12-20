"""25F84 1x public-window measurements. No image modifications."""
import json
from pathlib import Path
import sys

import numpy as np
from PIL import Image
from scipy.optimize import least_squares


def fit(crop, rim):
    # Generalized corner as a function of distances from the two outer edges.
    y, x = np.indices(crop.shape, dtype=float) + 0.5
    def residual(p):
        r,n = p
        a,b = r-x, r-y
        d = (np.maximum(0,a)**n + np.maximum(0,b)**n)**(1/n) + np.minimum(0,np.maximum(a,b))-r
        if rim:
            coverage = np.maximum(0,1-np.abs(d+0.5))
        else:
            coverage = np.clip(0.5-d,0,1)
        return (coverage-crop).ravel()
    result = least_squares(residual, [len(x)*0.85, 2.65],bounds=([1,1.5],[len(x)*1.5,5]))
    return dict(radius=result.x[0], exponent=result.x[1], rms=np.mean(result.fun**2)**.5)


def analyze(path):
    values = json.loads((path/'measurements.json').read_text())
    assert values['scale']==1 and values['expanded']['window']==[1140,764]
    assert values['scanlines']==[78,440]
    result={}
    for name in ('collapse','expand'):
        image = np.fromfile(path/(name+'.bgra'),np.uint8).reshape(-1,2,1140,4)
        samples = values[name]['secondsAndMarkerX']
        assert len(samples)==len(image)
        rows=[]
        for (seconds, marker), scan in zip(samples,image):
            # The right edge has a strong downward step where the rim meets
            # the exterior. The left rim can produce a stronger but earlier step.
            green=scan[1,:260,1].astype(int)
            drops=np.flatnonzero(np.diff(green)<-6)
            edge=int(drops[-1]+1) if drops.size else 0
            rows.append([seconds,edge,marker-32])
        result[name]=rows
        result[name+'MaxEdgeVsDetail']=max(abs(edge-x) for _,edge,x in rows)
    png=np.asarray(Image.open(path/'expanded.png')).astype(float)
    result['interiorRGB']=png[440,150,:3].tolist()
    result['rimRGB']=png[440,225,:3].tolist()
    result['selectedRGB']=png[65,120,:3].tolist()
    if values['appearance']=='dark':
        result['plateCornerFit']=fit(np.clip((png[8:32,202:226,1][:,::-1]-30)/29,0,1), True)
    else:
        result['selectionCornerFit']=fit(np.clip((250-png[52:64,204:216,1][:,::-1])/173,0,1),False)
    return result


if __name__=='__main__':
    base=Path(__file__).resolve().parent
    output = {name:analyze(base/name) for name in sys.argv[1:] or ('active','dark')}
    print(json.dumps(output,indent=2))
