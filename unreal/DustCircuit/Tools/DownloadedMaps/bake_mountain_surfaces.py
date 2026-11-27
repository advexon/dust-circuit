"""Bake route distance and a shared, meter-scale grain tile for the two mountain districts."""
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

PROJECT = Path(__file__).resolve().parents[2]
OUT = PROJECT / "Saved/DistrictExpansion"
SOURCE = PROJECT.parents[1] / "assets/rally"
SIZE = 4096
REACH = 16.0


def route_mask(key, layout):
    """Texel centres correspond to world XY in metres. Measure the union of every road."""
    span = layout["span"]
    metres = span / SIZE
    field = np.full((SIZE, SIZE), REACH, dtype=np.float32)
    apron = np.zeros((SIZE, SIZE), dtype=np.float32)
    centres = ((np.arange(SIZE, dtype=np.float32) + .5) / SIZE - .5) * span

    def interval(low, high):
        return slice(max(0, math.floor((low / span + .5) * SIZE)),
                     min(SIZE, math.ceil((high / span + .5) * SIZE)))

    for a, b in layout["edges"]:
        x, y = layout["nodes"][a]
        bx, by = layout["nodes"][b]
        dx, dy = bx-x, by-y
        xs, ys = interval(min(x,bx)-REACH, max(x,bx)+REACH), interval(min(y,by)-REACH,max(y,by)+REACH)
        px, py = centres[xs][None,:]-x, centres[ys][:,None]-y
        along = np.clip((px*dx + py*dy) / (dx*dx + dy*dy),0,1)
        np.minimum(field[ys,xs], np.hypot(px-dx*along, py-dy*along), out=field[ys,xs])

    for x, y in layout["nodes"]:
        xs, ys = interval(x-11,x+11), interval(y-11,y+11)
        radius = np.hypot(centres[xs][None,:]-x,centres[ys][:,None]-y)
        np.maximum(apron[ys,xs],np.clip((10-radius)/4,0,1),out=apron[ys,xs])

    # The coverage channel averages correctly when distant roads are narrower than a pixel.
    data = np.empty((SIZE,SIZE,3),dtype=np.uint8)
    data[:,:,0] = np.rint(255 * field / REACH)
    data[:,:,1] = np.rint(255 * np.maximum(np.clip((5.8-field)/1.8,0,1),apron*.66))
    data[:,:,2] = np.rint(255 * apron)
    Image.fromarray(data).save(OUT / ("T_MountainRoutes_"+key+".png"))
    print(key, f"{metres:.2f} m/texel", int(np.sum(data[:,:,1] > 127)), "road texels")


def grain_tile():
    # Preserve the photographed grain, stone bedding and relief. Store signed XY
    # normal components in B/A so color, relief and surface wear share one fetch.
    def get(name):
        with Image.open(SOURCE/(name+".webp")) as source:
            return source.convert("RGB").resize((1024,1024),Image.Resampling.LANCZOS)
    def grade(source):
        image = source.convert("L")
        values=np.asarray(image,dtype=np.float32)
        broad=np.asarray(image.filter(ImageFilter.GaussianBlur(28)),dtype=np.float32)
        signal=(values-broad)*1.5 + (broad-np.mean(broad))*.40
        scale=max(1.,float(np.percentile(np.abs(signal),95)))
        return np.uint8(np.clip(128+signal*72/scale,15,241))
    stone=grade(get("riverbed"))
    gravel=grade(get("cinder-color"))
    normal=np.asarray(get("cinder-normal"))
    packed=np.dstack((gravel,stone,normal[:,:,0],normal[:,:,1]))
    Image.fromarray(packed).save(OUT/"T_MountainGrain.png")


if __name__=="__main__":
    layouts=json.loads((OUT/"layouts.json").read_text(encoding="utf8"))
    for key in ("Terrain001","Terrain002"):
        route_mask(key,layouts[key])
    grain_tile()
