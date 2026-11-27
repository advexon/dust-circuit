"""Fit the licensed Fab and Kenney meshes to buggy mounts, keeping their artist UVs and separate emissive paint."""
import json
import struct
from pathlib import Path

import numpy as np
from PIL import Image

PROJECT = Path(__file__).resolve().parents[1]
ART = PROJECT.parents[1] / "assets/weapon-art"
OUT = PROJECT / "Saved/Authoring/armory"
FAB = PROJECT / "Saved/MarketplaceSource/PolynestLab-Alpha"
SWATCHES = {}


def gltf_faces(path):
    data = path.read_bytes()
    length = struct.unpack_from("<I", data, 12)[0]
    gltf = json.loads(data[20:20 + length])
    binary = data[28 + length:]
    fab = path.parent == FAB
    palette = Image.open(path.parent / ("Texture_Albedo_32.png" if fab else "Textures/colormap.png")).convert("RGB")

    def read(index):
        acc = gltf["accessors"][index]
        view = gltf["bufferViews"][acc["bufferView"]]
        count = {"VEC3": 3, "VEC2": 2, "SCALAR": 1}[acc["type"]]
        fmt = "<" + {5126: "f", 5125: "I", 5123: "H", 5121: "B"}[acc["componentType"]] * count
        offset = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        stride = view.get("byteStride", struct.calcsize(fmt))
        return np.array([struct.unpack_from(fmt, binary, offset + stride*i) for i in range(acc["count"])])

    def visit(index, parent):
        node = gltf["nodes"][index]
        assert np.allclose(node.get("rotation", [0, 0, 0, 1]), [0, 0, 0, 1]) and "matrix" not in node
        local = np.diag([*node.get("scale", [1, 1, 1]), 1.])
        local[:3, 3] = node.get("translation", [0, 0, 0])
        transform = parent @ local
        if "mesh" in node:
            for prim in gltf["meshes"][node["mesh"]]["primitives"]:
                attrib = prim["attributes"]
                verts = read(attrib["POSITION"]) @ transform[:3, :3].T + transform[:3, 3]
                uv = read(attrib["TEXCOORD_0"])
                for ids in read(prim["indices"]).reshape(-1, 3):
                    pts = verts[ids]
                    if np.linalg.norm(np.cross(pts[1]-pts[0],pts[2]-pts[0])) < 1.e-10:
                        continue
                    ordered_uv = uv[ids[[0,2,1]]]
                    u, v = np.mean(ordered_uv, axis=0) % 1.
                    rgb = palette.getpixel((min(palette.width-1,int(u*palette.width)), min(palette.height-1,int(v*palette.height))))
                    # Axis conversion preserves handedness. Unreal front faces are clockwise.
                    yield pts[[0,2,1]][:, [2,0,1]], "%02x%02x%02x"%rgb, node["name"], ordered_uv
        for child in node.get("children", []):
            yield from visit(child, transform)

    for root in gltf["scenes"][gltf.get("scene",0)]["nodes"]:
        yield from visit(root, np.identity(4))


def remap_metal(color, accent):
    rgb = bytes.fromhex(color)
    if rgb[0] > rgb[2]*1.4:
        tint = bytes.fromhex(accent)
        return "".join(f"{min(255,round(v*(.68+.32*rgb[0]/255))):02x}" for v in tint)
    level = sum(rgb)/3
    return "".join(f"{min(255,round(level*scale)):02x}" for scale in (.78,.86,.88))


def emit(name, faces, muzzle):
    rows, coords = [], []
    for pts,color,moves,uv in faces:
        rows.append([np.round(pts,4).tolist(),color,int(moves)])
        if uv is None:
            cell = SWATCHES.setdefault(color, len(SWATCHES))
            assert cell < 1024
            coords.append([[(32+cell%32+.5)/64,(cell//32+.5)/32]]*3)
        else:
            coords.append(np.round(np.clip(uv,0,1)*[.5,1.],7).tolist())
    out = {"faces":rows, "muzzle":list(muzzle), "uv":coords}
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/(name+".json")).write_text(json.dumps(out,separators=(",",":")))
    print(name, len(rows), out["muzzle"])


def mounted_blaster(name, number, length, width, accent):
    rows = list(gltf_faces(FAB/f"Cosmic_Retro_Blaster_{number}.glb"))
    pts = np.concatenate([p for p,_,_,_ in rows])
    low, high = pts.min(0), pts.max(0)
    scale = length / (high[0]-low[0])
    origin = (low+high)*.5
    origin[2] = low[2]
    # Compress the hand-grip below the casing to sit inside the fixed vehicle cradle.
    def fit(p):
        q = (p-origin) * np.array((scale, width/(high[1]-low[1]), scale))
        grip = (high[2]-low[2])*scale*.42
        q[:,2] = np.maximum(q[:,2]-grip,0.) + np.minimum(q[:,2],grip)*.33 + 7.
        return q
    faces = [(fit(p),color,True,uv) for p,color,_,uv in rows]
    for p,col,node,_ in gltf_faces(ART/"kenney-tower-defense/weapon-turret.glb"):
        if node!="barrel":
            faces.append((p*np.array((72.,63.,66.)),remap_metal(col,accent),False,None))
    tip = fit(pts[np.abs(pts[:,0]-high[0])<.001*(high[0]-low[0])])
    muzzle = (tip.max(0)+tip.min(0))*.5 + [1.,0.,0.]
    emit(name,faces, muzzle.round(3))


def make_launcher():
    folder=ART/"kenney-tower-defense"
    pod=[]
    for p,col,node,_ in gltf_faces(folder/"weapon-cannon.glb"):
        if node=="barrel":
            for side in (-13.,13.):
                pod.append((p*np.array((155.,78.,81.))+[0,side,0],remap_metal(col,"e69b43"),True,None))
        else:
            pod.append((p*np.array((105.,83.,81.)),remap_metal(col,"db8145"),False,None))
    emit("SM_Launcher",pod,(45.,-13.,31.))


if __name__=="__main__":
    mounted_blaster("SM_Standard",11,83.,29.,"cc9835")
    mounted_blaster("SM_Repeater",1,111.,29.,"447f86")
    mounted_blaster("SM_Scatter",10,78.,36.,"a25f40")
    make_launcher()
    for suffix, source in (("Paint","Albedo"),("Glow","Emissive")):
        texture = Image.new("RGB",(64,32))
        texture.paste(Image.open(FAB/f"Texture_{source}_32.png").convert("RGB"),(0,0))
        if suffix=="Paint":
            for color,cell in SWATCHES.items():
                texture.putpixel((32+cell%32,cell//32),tuple(bytes.fromhex(color)))
        texture.save(OUT/f"T_Armory{suffix}.png")
