"""Compute a seamless four-channel 2D field for the sky, rock and surface shaders."""
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
from PIL import Image


def bake():
    rng = np.random.default_rng(230288)
    y, x = np.indices((1024, 1024), dtype=np.float32) / 1024

    def field(u, v, persistence, octaves):
        noise = np.zeros_like(x)
        for i in range(octaves):
            n = 5 << i
            layer = rng.standard_normal((n, n)).astype(np.float32)
            noise += map_coordinates(layer, (u*n, v*n), order=3, mode="grid-wrap") * persistence**i
        return noise / np.std(noise)

    # Integrate a displaced cloud deck toward the light. The green channel
    # encodes optical depth, so the sky only needs a single filtered lookup.
    wx, wy = field(x, y, .56, 5), field(y, x, .58, 5)
    density = field(x+.027*wx, y+.024*wy, .64, 8)
    cover = np.clip(.51 + .18*density, .01, .99)
    depth = np.zeros_like(cover)
    for offset in range(1, 33):
        depth += np.maximum(0, np.roll(cover, (-offset, offset//2), (0, 1))-.35-.006*offset)
    erosion = field(x+.03*wy, y+.045*wx, .71, 7)
    flakes = field(y, x, .73, 8)
    data = np.stack((cover, np.exp(-.126*depth), .5+.174*erosion, .5+.17*flakes), axis=2)
    path = Path(__file__).resolve().parents[2]/"Saved"/"T_WeatherField.png"
    Image.fromarray(np.uint8(np.clip(data*255, 0, 255))).save(path)
    print(path)

    # Distinct rock field. Stretch a warped, fractured ridge system in the
    # direction of drainage. Bake local slope and shelter so the distant
    # geometry can respond to each map's sun without tracing extra shadows.
    u = x + .019*wx + .008*erosion
    v = y + .013*wy
    crest = np.zeros_like(x)
    for i in range(7):
        n = 6 << i
        values = rng.standard_normal((n//2, n)).astype(np.float32)
        cell = map_coordinates(values, (v*n*.5, u*n), order=1, mode="grid-wrap")
        crest += (.53-abs(cell)) * .56**i
    crest += .11*flakes
    def blur(sigma):
        return gaussian_filter(crest, sigma, mode='wrap')
    def slope(axis):
        d = sum((np.roll(f, 1, axis) - np.roll(f, -1, axis))*w for f,w in scales)
        return .5 + .195*np.tanh(d/np.std(d)) + .08*d/np.std(d)
    scales = [(crest,.33), (blur(1.2),.54), (blur(4),.79)]
    shelter = .5 + .63*(crest-blur(7)) + .22*(crest-blur(23))
    geology = np.stack((.5+.32*crest, slope(1), shelter, slope(0)), axis=2)
    path = path.with_name("T_Scree.png")
    Image.fromarray(np.uint8(np.clip(geology*255, 0, 255))).save(path)
    print(path)


if __name__ == "__main__":
    bake()
