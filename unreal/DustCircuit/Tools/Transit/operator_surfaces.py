"""Extract licensed operator maps, albedo tints and alpha cutouts from the source glTF."""
from pathlib import Path
import sys,struct,json,re
src,out=map(Path,sys.argv[1:3])
manifest=json.loads((out/"operator.json").read_text())
for f in sorted(src.glob("*.glb")):
    if "_anim" in f.name:continue
    data=f.read_bytes();l=struct.unpack_from("<I",data,12)[0];doc=json.loads(data[20:20+l]);buf=data[28+l:]
    for m in doc["materials"]:
        s=m["pbrMetallicRoughness"];col=s.get("baseColorFactor",[1,1,1,1]);p=dict(color=col[:3],rough=s.get("roughnessFactor",.5),metal=s.get("metallicFactor",0),alpha=col[3],em=0)
        for k,ti in (("base",s.get("baseColorTexture")),("normal",m.get("normalTexture"))):
            if ti is None:continue
            im=doc["images"][doc["textures"][ti["index"]]["source"]];v=doc["bufferViews"][im["bufferView"]];v0=v.get("byteOffset",0)
            name=re.sub("[^A-Za-z0-9_]","_",im["name"]);(out/(name+(".png" if im["mimeType"]=="image/png" else ".jpg"))).write_bytes(buf[v0:v0+v["byteLength"]]);p[k]=name
        if m.get("alphaMode")=="MASK":p["mask"]=p["base"]
        manifest["materials"][m["name"]]=p
(out/"operator.json").write_text(json.dumps(manifest,indent=2))
