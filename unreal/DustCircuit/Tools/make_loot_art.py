"""Bake the vehicle hardware and loot props into triangle buffers for UE Geometry Script."""
import json
import math
import struct
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT/"Tools/LootArt"
OUT = ROOT/"Saved/Authoring/loot"
OUT.mkdir(parents=True, exist_ok=True)
STEEL, DARK, RUBBER, SILVER = "34424a", "202e35", "1d2326", "abb5b0"
TEAL, ORANGE, WHITE = "17d5be","ff8738","e4dec7"

def minus(a,b): return tuple(x-y for x,y in zip(a,b))
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def average(rows): return tuple(sum(v)/len(rows) for v in zip(*rows))

class Model:
    def __init__(self): self.faces=[]
    def face(self, points, outward, color):
        first=points[0]
        for i in range(1,len(points)-1):
            a,b=points[i:i+2]
            n=cross(minus(a,first),minus(b,first))
            if dot(n,n)<.000001: continue
            if dot(n,outward)>0: a,b=b,a
            self.faces.append(([first,a,b],color))
    def loop_solid(self,rings,color):
        center=average([p for row in rings for p in row])
        for cap in (rings[0],rings[-1]):
            self.face(cap,minus(average(cap),center),color)
        for r,s in zip(rings,rings[1:]):
            for i in range(len(r)):
                j=(i+1)%len(r)
                face=[r[i],r[j],s[j],s[i]]
                self.face(face,minus(average(face),center),color)
    def box(self, xyz, size, color, bevel=1.5):
        x,y,z=xyz
        a,b,h=[n/2 for n in size]
        cut=min(bevel,a*.5,b*.5,h*.5)
        ring=[(-a+cut,-b),(a-cut,-b),(a,-b+cut),(a,b-cut),(a-cut,b),(-a+cut,b),(-a,b-cut),(-a,-b+cut)]
        self.loop_solid([[(x+px*k,y+py*k,z+dz) for px,py in ring] for dz,k in [(-h,.95),(-h+cut,1),(h-cut,1),(h,.95)]],color)
    def tube(self,xyz,profile,color,axis='x',sides=12):
        x,y,z=xyz
        def point(t,r,i):
            c=r*math.cos(i*math.tau/sides);s=r*math.sin(i*math.tau/sides)
            return (x+t,y+c,z+s) if axis=='x' else (x+c,y+s,z+t)
        self.loop_solid([[point(t,r,i) for i in range(sides)] for t,r in profile],color)
    def write(self,name):
        (OUT/(name+'.json')).write_text(json.dumps(self.faces,separators=(',',':')))

def kenney_repeater(model):
    raw=(SOURCE/"blaster-repeater.glb").read_bytes()
    n=struct.unpack_from("<I",raw,12)[0]
    gltf=json.loads(raw[20:20+n]); binary=raw[28+n:]
    palette=Image.open(SOURCE/'Textures/colormap.png').convert("RGB")
    def read(index):
        a=gltf['accessors'][index]; v=gltf['bufferViews'][a['bufferView']]
        fmt='<'+{5126:'f',5125:'I',5123:'H',5121:'B'}[a['componentType']]*{'VEC2':2,'VEC3':3,'SCALAR':1}[a['type']]
        step=v.get('byteStride',struct.calcsize(fmt))
        offset=v.get('byteOffset',0)+a.get('byteOffset',0)
        return [struct.unpack_from(fmt,binary,offset+i*step) for i in range(a['count'])]
    for node in gltf['nodes']:
        dx,dy,dz=node.get('translation',[0,0,0])
        for part in gltf['meshes'][node['mesh']]['primitives']:
            at=part['attributes']
            points=[((z+dz)*70,(x+dx)*70,14+(y+dy)*63) for x,y,z in read(at['POSITION'])]
            normals=[(z,x,y) for x,y,z in read(at['NORMAL'])]
            uv=read(at['TEXCOORD_0']);ids=[p[0] for p in read(part['indices'])]
            for i in range(0,len(ids),3):
                tri=ids[i:i+3];u,v=average([uv[k] for k in tri])
                rgb=palette.getpixel((min(palette.width-1,int((u%1)*palette.width)),min(palette.height-1,int((v%1)*palette.height))))
                model.face([points[k] for k in tri],average([normals[k] for k in tri]),'%02x%02x%02x'%rgb)
def base(model,width):
    model.box((0,0,3),(49,width,6),DARK)
    model.tube((0,0,7),[(-4,19),(0,20),(6,17)],SILVER,'z',16)
    model.box((0,0,14),(35,width*.75,9),STEEL)
def rocket(m,xyz,scale=1):
    x,y,z=xyz
    def tube(profile,color): m.tube((x,y,z),[(t*scale,r*scale) for t,r in profile],color)
    tube([(-27,5),(-22,7),(13,7)],WHITE)
    tube([(13,7),(19,6),(30,.6)],ORANGE)
    tube([(-30,4),(-25,6)],DARK)
    for side in (-1,1):
        m.box((x-18*scale,y+side*7*scale,z),(12*scale,10*scale,2.6*scale),ORANGE)
        m.box((x-18*scale,y,z+side*7*scale),(12*scale,2.6*scale,10*scale),ORANGE)
def launcher(m):
    base(m,59)
    m.box((0,0,28),(90,64,26),DARK,5)
    m.box((-4,0,41),(72,64,8),ORANGE,3)
    for y in (-18,18):
        m.tube((0,y,35),[(-47,13),(-43,16),(39,16),(45,13)],STEEL)
        m.tube((0,y,35),[(37,17),(45,17)],SILVER)
        m.tube((0,y,35),[(45,12),(46,12)],RUBBER)
        rocket(m,(30,y,35),.82)
        for x in (-31,17):m.box((x,y,50),(6,23,3),ORANGE)
def crate(m,color,missile):
    m.box((0,0,8),(115,82,15),RUBBER,5)
    m.box((0,0,31),(110,80,49),STEEL,5)
    m.box((0,0,55),(119,88,12),DARK,5)
    m.box((0,0,62),(106,78,6),color,3)
    for x in (-42,42):
        m.box((x,0,34),(9,87,57),DARK)
        m.box((x,-43,42),(11,4,11),SILVER)
        m.box((x,43,42),(11,4,11),SILVER)
    for y in (-41,41):
        m.box((0,y,34),(54,3,17),DARK)
        for x in (-15,0,15):m.box((x,y*1.04,34),(7,3,10),color)
    if missile:
        for y in (-14,14):rocket(m,(0,y,76),.9)
    else:
        for y in (-18,0,18):m.tube((0,y,70),[(-25,5),(24,5),(29,3)],WHITE)
gun=Model();base(gun,43);kenney_repeater(gun);gun.write("SM_Repeater")
pod=Model();launcher(pod);pod.write("SM_MissilePod")
round_model=Model();rocket(round_model,(0,0,0));round_model.write("SM_ArcMissile")
for name,missile in [('SM_GunCache',False),('SM_MissileCache',True)]:
    m=Model();crate(m,ORANGE if missile else TEAL,missile);m.write(name)

rack=Model()
for x in (-22,22):
    rack.box((x,0,3),(10,126,6),STEEL,2)
    for y in (-56,56):
        rack.box((x,y,-4),(11,10,12),DARK,2)
        rack.tube((x,y,6),[(0,3),(2,3)],SILVER,'z',6)
for y in (-44,44):
    rack.box((0,y,6),(56,14,6),DARK,2)
rack.write("SM_RoofRack")
