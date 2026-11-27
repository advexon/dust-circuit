"""Stage and validate Poly Haven's CC0 depot architecture and material sources."""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import sys

import requests

root=Path(sys.argv[1]).resolve()
root.mkdir(exist_ok=True,parents=True)
agent={"User-Agent":"DustCircuit Depot authoring/1.0 (offline game production)"}
models=("modular_factory_facade","modular_electricity_poles","utility_box_02")
surfaces=("worn_asphalt","worn_corrugated_iron")
def remote(url):
    res=requests.get(url, headers=agent, timeout=70)
    res.raise_for_status()
    return res
def get_file(item):
    path,record=item
    if not path.is_file() or hashlib.md5(path.read_bytes()).hexdigest()!=record["md5"]:
        path.parent.mkdir(exist_ok=True,parents=True)
        data=remote(record["url"]).content
        assert hashlib.md5(data).hexdigest()==record["md5"], path
        path.write_bytes(data)
def prepare(asset):
    dest=root/asset
    dest.mkdir(exist_ok=True)
    spec=remote("https://api.polyhaven.com/files/"+asset).json()
    details=remote("https://api.polyhaven.com/info/"+asset).json()
    (dest/"metadata.json").write_text(json.dumps(details,indent=2),encoding="utf-8")
    if asset in models:
        record=spec["gltf"]["1k"]["gltf"]
        files={asset+".gltf":record,**record["include"]}
    else:
        files={kind+".jpg":spec[kind]["1k"]["jpg"] for kind in ("Diffuse","arm","nor_dx")}
    manifest={rel:{k:entry[k] for k in ("url","size","md5")} for rel,entry in files.items()}
    (dest/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        list(pool.map(get_file,[(dest/name,v) for name,v in files.items()]))
    print(asset,len(files),"files",flush=True)
with concurrent.futures.ThreadPoolExecutor(3) as pool:
    list(pool.map(prepare,(*models,*surfaces)))