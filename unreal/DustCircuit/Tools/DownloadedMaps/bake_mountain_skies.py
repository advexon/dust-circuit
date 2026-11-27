"""Build the two mountain sky plates from the same HDR sources used by the lighting probes."""
import hashlib
from pathlib import Path

import cv2
import numpy as np
from PIL import Image


project = Path(__file__).resolve().parents[2]
cache = project.parents[1] / "output/playwright/realism/source"
output = project / "Saved/DistrictExpansion"
sources = {
    "Terrain001": "5d241321fdf2bb938210f4fdb0da722b",  # Goegap
    "Terrain002": "04f68f6b765e6f940fabbc4820690f8a",  # Horn-koppe Snow
}

for district, checksum in sources.items():
    data = (cache / checksum).read_bytes()
    assert hashlib.md5(data).hexdigest() == checksum
    image = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_UNCHANGED)
    assert image.shape == (2048, 4096, 3) and image.dtype == np.float32
    luminance = image[:, :, 0] * .0722 + image[:, :, 1] * .7152 + image[:, :, 2] * .2126
    horizon_white = np.percentile(luminance[890:1080:5, ::5], 70)
    image *= .72 / horizon_white
    # Roll off bright areas together across RGB to retain their hue. Unreal
    # will apply display tonemapping again when the unlit dome is drawn.
    image /= 1. + image.max(axis=2, keepdims=True)
    srgb = np.where(image <= .0031308, 12.92 * image, 1.055 * image ** (1 / 2.4) - .055)
    encoded = np.uint8(np.clip(srgb * 255 + .5, 0, 255))[:, :, ::-1]
    Image.fromarray(encoded).save(output / f"T_MountainSky_{district}.png")
