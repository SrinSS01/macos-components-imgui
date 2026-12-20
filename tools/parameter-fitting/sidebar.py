"""Fit shared easing and duration to both macOS 25F84 key-window recordings."""
import json
from pathlib import Path
import numpy as np
from scipy.optimize import least_squares

base = Path(__file__).resolve().parents[2]/'reference/measurements/sidebar'
data = json.loads((base/'analysis.json').read_text())
traces = {}
for mode in ('active', 'dark'):
    for action in ('collapse', 'expand'):
        t, x, detail = np.array(data[mode][action]).T
        if not np.array_equal(x,detail):
            raise ValueError('Native detail and rim disagree')
        traces[mode,action] = (t,226-x if action=='collapse' else x)


def errors(p,key):
    t, x = traces[key]
    delay = p[0] if key[1]=='collapse' else p[1]
    elapsed = np.clip((t-delay)/p[2],0,1)
    u = elapsed.copy()
    # Invert the monotone time component of a symmetric cubic Bezier.
    a = p[3]
    for _ in range(6):
        h = u*(1-u)
        u -= (u*u*(3-2*u) + 3*a*h*(1-2*u) - elapsed)/(6*h+3*a*(1-6*h))
    return 226*u*u*(3-2*u)-x


fit = least_squares(lambda p: np.concatenate([errors(p,k) for k in traces]),
                    [.01,.02,.23,1/3], bounds=([0,0,.1,.2],[.2,.2,.5,.6]))
result = dict(zip(('collapseDelay','expandDelay','duration','timeHandle'),fit.x))
for k in traces:
    e = errors(fit.x,k)
    result['/'.join(k)] = dict(samples=len(e), peak_px=max(abs(e)),
                               rms_px=np.sqrt(np.mean(e*e)))
print(json.dumps(result,indent=2))
