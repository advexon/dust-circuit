"""Bake the tileable crack and swell masks used by lava crust, lake ice and open water.

R: closeness to a crack, G: a second finer crack network, B: slow turbulence, A: sea swell height.
Every channel wraps, so one 1024 texture covers a district at several scales.
"""
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

SIZE = 1024
rng = np.random.default_rng(26026)


def noise(cells, octaves=5):
    """Periodic value noise from filtered white noise, normalised to 0..1."""
    total = np.zeros((SIZE, SIZE))
    for k in range(octaves):
        field = gaussian_filter(rng.standard_normal((SIZE, SIZE)), SIZE/(cells*2**k*2.6), mode='wrap')
        total += field/field.std()*.55**k
    lo, hi = np.percentile(total, (.5, 99.5))
    return np.clip((total-lo)/(hi-lo), 0, 1)


def cracks(count, warp, reach):
    """Distance to the nearest Voronoi edge, bent by noise so no crack runs straight."""
    seeds = rng.random((count, 2))
    ring = np.array([(i, j) for i in (-1, 0, 1) for j in (-1, 0, 1)])
    tree = cKDTree((seeds[None]+ring[:, None]).reshape(-1, 2))
    y, x = np.mgrid[0:SIZE, 0:SIZE]/SIZE
    x = x+warp*(noise(5)-.5)+warp*.35*(noise(24)-.5)
    y = y+warp*(noise(5)-.5)+warp*.35*(noise(24)-.5)
    d, _ = tree.query(np.stack([x % 1, y % 1], -1).reshape(-1, 2), k=2)
    edge = (d[:, 1]-d[:, 0]).reshape(SIZE, SIZE)*np.sqrt(count)
    # Break up the network so some seams pinch shut.
    edge += .16*np.clip(noise(9)-.48, 0, 1)
    return np.clip(1-edge/reach, 0, 1)


swell = noise(11, 4)
layers = [cracks(46, .085, .62), cracks(330, .03, .55), noise(6, 6), swell]
out = Path(__file__).resolve().parents[2]/'Saved/T_Fissures.png'
Image.fromarray((np.stack(layers, -1)*255+.5).astype('uint8')).save(out)
seam = max(np.abs(l[0]-l[-1]).mean()-np.abs(l[0]-l[1]).mean() for l in layers)
assert seam < .03, seam
print('FISSURES', out, [round(float(l.mean()), 3) for l in layers])
