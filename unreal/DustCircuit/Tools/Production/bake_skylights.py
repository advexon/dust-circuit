"""Bake a sky light probe for each open district from the same palette its visible sky uses.

Wet concrete, lake ice and car paint reflect these, so they have to agree with the dome overhead.
"""
import ast
from pathlib import Path

import cv2
import numpy as np
from scipy.ndimage import gaussian_filter

here = Path(__file__).resolve()
project = here.parents[2]
# Read the palette without importing Unreal.
tree = ast.parse((here.parent/'author_spectacle26.py').read_text())
node = next(n.value for n in tree.body if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') == 'LOOK')
LOOK = {k.value: {w.arg: ast.literal_eval(w.value) for w in v.keywords} for k, v in zip(node.keys, node.values)}
SUFFIX = {'CinderBasin': 'cinder', 'WhiteoutRelay': 'relay', 'TidebreakPort': 'port', 'EmberCaldera': 'caldera'}
# Average level relative to the probe each district was first balanced with, and the light off the ground.
LEVEL = {'cinder': (1., (.30, .13, .06)), 'relay': (.95, (.34, .42, .52)), 'port': (.72, (.05, .055, .058)), 'caldera': (.80, (.16, .045, .02))}
W, H = 1024, 512


def smooth(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


for key, look in LOOK.items():
    name = SUFFIX[key]
    rng = np.random.default_rng(len(key))
    old = cv2.imread(str(project.parents[1]/'assets/rally'/(name+'-light.hdr')), cv2.IMREAD_UNCHANGED)
    luma = np.array([.0722, .7152, .2126])
    target = float((np.minimum(old[:old.shape[0]//2], 40)@luma).mean())*LEVEL[name][0]
    lat = (.5-(np.arange(H)+.5)/H)*np.pi
    up = np.sin(lat)[:, None, None]
    col = {k: np.array(look[k]) for k in ('zenith', 'mid', 'horizon', 'lit', 'shade')}
    sky = col['mid']+(col['zenith']-col['mid'])*smooth(.1, .62, up)
    sky = col['horizon']*.62+(sky-col['horizon']*.62)*smooth(-.01, .25, up)
    noise = sum(gaussian_filter(rng.standard_normal((H, W)), s, mode=('nearest', 'wrap'))*s for s in (6, 14, 34))
    noise = (noise-noise.min())/np.ptp(noise)
    cover = smooth(np.quantile(noise, look['cover'])-.05, np.quantile(noise, look['cover'])+.12, noise)[..., None]
    cloud = col['shade']+(col['lit']-col['shade'])*(.18+.45*gaussian_filter(noise, 5, mode=('nearest', 'wrap')))[..., None]
    sky = np.broadcast_to(sky, (H, W, 3))*(1-cover*.9)+cloud*cover*.9
    sky = np.where(up > 0, sky*target/(sky[:H//2]@luma[::-1]).mean(), 0)
    below = np.array(LEVEL[name][1])*target
    image = np.where(up > 0, sky, below)
    out = project/'Saved'/('SkyLight26_'+name+'.hdr')
    assert cv2.imwrite(str(out), image[..., ::-1].astype('float32'))
    print(name, 'old', round(float((np.minimum(old, 40)@luma).mean()), 3), 'level', round(target, 3))
