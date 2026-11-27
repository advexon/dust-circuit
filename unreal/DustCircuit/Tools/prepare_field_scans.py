"""Bake CC0 glTF scans into the compact mesh and texture format shared by both editions."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib
import io
import json
import struct
import subprocess

import numpy as np
from PIL import Image
import requests
from scipy.spatial.transform import Rotation

root = Path(__file__).resolve().parents[1]
stage = root/'Saved/Authoring/field-scans'
output = root.parents[1]/'assets/field'
stage.mkdir(parents=True, exist_ok=True)
output.mkdir(parents=True, exist_ok=True)
models = {
    'Generator': ('portable_generator', 1.35), 'FreightBox': ('wooden_crate_02', 1.3),
    'Jersey': ('concrete_road_barrier', 3), 'Drum': ('barrel_03', 1),
    'Snag': ('dead_tree_trunk', 6), 'Outcrop': ('namaqualand_boulder_04', 10),
    'Scree': ('rock_09', 2.2), 'Brush': ('shrub_02', 1.7),
    'GasBottle': ('propane_tank', 1.1), 'FuelCan': ('metal_jerrycan', .57),
}
def download(record, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() and hashlib.md5(path.read_bytes()).hexdigest()==record['md5']: return
    r=requests.get(record['url'],timeout=90);r.raise_for_status()
    assert hashlib.md5(r.content).hexdigest()==record['md5'],path
    path.write_bytes(r.content)

def prepare(entry):
    label,(asset,span)=entry
    folder=stage/asset
    folder.mkdir(exist_ok=True)
    metadata=requests.get('https://api.polyhaven.com/files/'+asset,timeout=35).json()
    model=metadata['gltf']['1k']['gltf']
    download(model,folder/'source.gltf')
    for rel,record in model['include'].items():download(record,folder/rel)
    original=json.loads((folder/'source.gltf').read_text())
    # Shrub source offers four independent bush variants. Bake the first specimen.
    if label=='Brush':
        original['scenes'][0]['nodes']=[original['scenes'][0]['nodes'][0]]
    (folder/'selected.gltf').write_text(json.dumps(original))
    cli=root/'Saved/Authoring/model-tools/node_modules/gltfpack/cli.js'
    subprocess.run(['node',str(cli),'-i',str(folder/'selected.gltf'),'-o',str(folder/'reduced.gltf'),'-noq','-si','0.31','-tr','-km','-kv'],check=True)
    d=json.loads((folder/'reduced.gltf').read_text())
    buf=(folder/d['buffers'][0]['uri']).read_bytes()
    def accessor(k):
        a=d['accessors'][k];v=d['bufferViews'][a['bufferView']]
        dims={'VEC3':3,'VEC2':2,'SCALAR':1}[a['type']]
        dtype=np.dtype({5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']])
        return np.ndarray((a['count'],dims),dtype,buf,v.get('byteOffset',0)+a.get('byteOffset',0),strides=(v.get('byteStride',dims*dtype.itemsize),dtype.itemsize))
    rows=[];indices=[]
    def visit(idx,parent):
        node=d['nodes'][idx]
        m=np.eye(4)
        if 'matrix' in node:m=np.array(node['matrix']).reshape(4,4).T
        else:
            m[:3,:3]=Rotation.from_quat(node.get('rotation',[0,0,0,1])).as_matrix()@np.diag(node.get('scale',[1,1,1]))
            m[:3,3]=node.get('translation',[0,0,0])
        m=parent@m
        if 'mesh' in node:
            for part in d['meshes'][node['mesh']]['primitives']:
                if 'glass' in d['materials'][part['material']].get('name',''):continue
                attrs=part['attributes']
                pos=accessor(attrs['POSITION'])@m[:3,:3].T+m[:3,3]
                norm=accessor(attrs['NORMAL'])@np.linalg.inv(m[:3,:3])
                norm/=np.maximum(1e-7,np.linalg.norm(norm,axis=1,keepdims=True))
                indices.extend((accessor(part['indices']).flatten().astype(np.int64)+sum(len(r) for r in rows)).tolist())
                rows.append(np.column_stack([pos,norm,accessor(attrs['TEXCOORD_0'])]))
        for child in node.get('children',[]):visit(child,m)
    for idx in d['scenes'][d.get('scene',0)]['nodes']:visit(idx,np.eye(4))
    vertices=np.concatenate(rows).astype('<f4');xyz=vertices[:,:3]
    lo=xyz.min(0);hi=xyz.max(0);xyz-=np.array([(lo[0]+hi[0])/2,lo[1],(lo[2]+hi[2])/2])
    xyz*=span/max(hi-lo)
    (output/(label+'.mesh')).write_bytes(struct.pack('<II',len(vertices),len(indices))+vertices.tobytes()+np.asarray(indices,dtype='<u4').tobytes())
    for name,token in [('color','_diff_'),('normal','_nor_gl_'),('orm','_arm_')]:
        rel=next(s for s in model['include'] if token in s)
        image=Image.open(folder/rel).convert('RGB')
        image.thumbnail((1024,1024))
        if label=='Brush' and name=='color':
            masks=metadata['Alpha']['1k'];mask=next(iter(masks.values()))
            download(mask,folder/'mask.png')
            image.putalpha(Image.open(folder/'mask.png').convert('L').resize(image.size))
        image.save(stage/(label+'-'+name+'.png'))
        image.save(output/(label+'-'+name+'.webp'),quality=90,method=4)
    print(label,len(indices)//3,'triangles',flush=True)
if __name__=='__main__':
    Image.open(root.parents[1]/'assets/rally/steel-color.webp').save(stage/'SurfaceWear.png')
    with ThreadPoolExecutor(4) as pool:list(pool.map(prepare,models.items()))
