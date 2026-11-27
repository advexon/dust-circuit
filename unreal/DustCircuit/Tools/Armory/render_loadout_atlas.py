"""Bake inventory cutouts from the normalized game meshes used on the buggy."""
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

PROJECT = Path(__file__).resolve().parents[2]
BAKE_DIR = PROJECT / "Saved/Authoring/armory"
TILE_WIDTH, TILE_HEIGHT, SS = 128, 64, 3


def unit(axis):
    vector = np.array(axis, dtype=float)
    return vector / np.linalg.norm(vector)


def render_mesh(path):
    # Orthographic side/front view. Sample the actual model's face colors in linear light.
    faces = json.loads(path.read_text(encoding="utf-8"))["faces"]
    view = unit((0.32, -1, 0.48))
    right = unit(np.cross((0, 0, 1), view))
    up = unit(np.cross(view, right))
    projection = np.stack([right, -up, view], axis=1)
    polygons = [(np.asarray(points) @ projection, rgb) for points, rgb, *_ in faces]
    bounds = np.concatenate([pos[:, :2] for pos, _ in polygons])
    span = np.ptp(bounds, axis=0)
    center = (bounds.max(axis=0) + bounds.min(axis=0)) * 0.5
    width, height = TILE_WIDTH*SS, TILE_HEIGHT*SS
    size = min((width-10*SS)/max(span[0], 1), (height-8*SS)/max(span[1], 1))
    image = np.zeros((height, width, 4), dtype=np.uint8)
    depth = np.full((height, width), -np.inf)
    light = unit((-0.42, -0.72, 0.56))
    for pos, rgb in polygons:
        projected = (pos[:, :2]-center)*size + (width/2, height/2)
        normal = np.cross(pos[1]-pos[0], pos[2]-pos[0])
        norm = np.linalg.norm(normal)
        if norm < 1e-8:
            continue
        normal /= norm
        if normal[2] < 0:
            normal = -normal
        base = np.frombuffer(bytes.fromhex(rgb), dtype=np.uint8).astype(float)
        gain = 0.65 + 0.45*max(0, np.dot(normal, light))
        color = np.clip(np.power(base/255.0, 2.2)*gain, 0, 1)**(1/2.2)*255
        # Game mesh input is triangulated or convex. Z-buffer the cutout to retain overlapping barrels.
        for k in range(1, len(pos)-1):
            indices = [0, k, k+1]
            a, b, c = projected[indices]
            x0,y0 = np.maximum(np.floor(np.min([a,b,c],axis=0)).astype(int),0)
            x1,y1 = np.minimum(np.ceil(np.max([a,b,c],axis=0)).astype(int),[width-1,height-1])
            if x1<x0 or y1<y0:
                continue
            ab,ac = b-a,c-a
            determinant = ab[0]*ac[1]-ab[1]*ac[0]
            if abs(determinant)<1e-8:
                continue
            yy,xx=np.mgrid[y0:y1+1,x0:x1+1]
            dx,dy=xx+0.5-a[0],yy+0.5-a[1]
            wb=(dx*ac[1]-dy*ac[0])/determinant
            wc=(ab[0]*dy-ab[1]*dx)/determinant
            wa=1-wb-wc
            z=wa*pos[0,2]+wb*pos[k,2]+wc*pos[k+1,2]
            target=depth[y0:y1+1,x0:x1+1]
            visible=(wa>=0)&(wb>=0)&(wc>=0)&(z>target)
            target[visible]=z[visible]
            image[y0:y1+1,x0:x1+1][visible]=(*color,255)
    cutout = Image.fromarray(image)
    outline = Image.new("RGBA", cutout.size, (190,207,199,0))
    outline.putalpha(cutout.getchannel("A").filter(ImageFilter.MaxFilter(5)).point(lambda a: a//2))
    return Image.alpha_composite(outline, cutout).resize((TILE_WIDTH,TILE_HEIGHT),Image.Resampling.LANCZOS)


def repair_kit():
    # Repair has no roof model. A case with a contrasting cross identifies the utility slot.
    image=Image.new("RGBA",(TILE_WIDTH*SS,TILE_HEIGHT*SS))
    draw=ImageDraw.Draw(image)
    def box(rect,color,r=2):
        draw.rounded_rectangle(tuple(v*SS for v in rect),radius=r*SS,fill=color)
    box((50,6,78,19),"#9eaea6",4)
    box((54,10,74,19),"#192725",2)
    box((34,15,94,54),"#adc1b7",5)
    box((36,18,92,52),"#384944",4)
    box((39,22,89,48),"#577468",2)
    box((59,23,68,46),"#e1f7e9",1)
    box((52,30,75,39),"#e1f7e9",1)
    return image.resize((TILE_WIDTH,TILE_HEIGHT),Image.Resampling.LANCZOS)


if __name__ == "__main__":
    atlas=Image.new("RGBA",(TILE_WIDTH*4,TILE_HEIGHT))
    for i,kind in enumerate(("Repeater","Launcher","Scatter")):
        atlas.paste(render_mesh(BAKE_DIR/f"SM_{kind}.json"),(i*TILE_WIDTH,0))
    atlas.paste(repair_kit(),(3*TILE_WIDTH,0))
    atlas.save(BAKE_DIR/"T_LoadoutAtlas.png")
