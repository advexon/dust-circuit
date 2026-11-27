"""Bake racing lines, starting grids, supply stops and north-up plates in arena metres."""
from pathlib import Path
import json, math
import cv2
import numpy as np
from PIL import Image

PROJECT = Path(__file__).resolve().parents[2]
OUT = PROJECT / "Saved/DistrictExpansion"
OUT.mkdir(exist_ok=True)
ROOT = PROJECT.parents[1] / "assets/maps"

# Circuit points were traced along the center of the downloaded road mesh in its XY projection.
CIRCUITS = {
 "OsmicRally": (800, 5, [20476.741,-306.46405], [(225,165),(227,145),(239,137),(253,140),(278,151),(296,152),(314,145),(342,124),(367,112),(400,108),(448,110),(463,116),(474,128),(478,152),(478,235),(474,253),(465,267),(449,278),(430,281),(383,284),(354,291),(335,307),(320,329),(312,345),(311,360),(318,374),(337,396),(347,416),(348,440),(344,464),(340,476),(327,486),(299,491),(284,487),(267,474),(247,457),(232,450),(211,448),(174,458),(157,459),(145,452),(129,431),(123,411),(122,389),(128,379),(140,371),(159,366),(195,360),(211,354),(222,341),(225,325)], ["Pit Straight","Switchback","High Gate","Tree Bend","South Hairpin","Gravel Cut","Outer Kerb"]),
 "SmallCircuit": (600, 7, [123.5504,349.7432], [(121,166),(128,149),(146,129),(173,105),(196,93),(216,90),(238,94),(265,105),(292,122),(328,152),(365,181),(389,192),(421,202),(438,214),(455,237),(469,266),(478,298),(480,331),(476,362),(468,384),(456,399),(442,405),(414,402),(398,406),(381,419),(366,443),(345,478),(329,497),(311,505),(290,504),(274,497),(262,483),(254,454),(249,421),(238,386),(229,347),(222,321),(209,299),(178,268),(151,240),(133,215),(123,193)], ["Start Gantry","North Curve","Long Straight","Outer Wall","Double Apex","Return Bend","Pit Gate"])
}
# Outer sweeps, links to the infield and a shared crossing give bots multiple approaches.
MOUNTAINS = {
 "Terrain001": ([( -760,-870),(-1140,-180),(-980,580),(-395,1080),(385,1190),(1020,730),(1190,65),(850,-700),(205,-1090),(-270,-1230),(-510,-270),(-170,260),(370,330),(580,-200),(5,-285)],[(1,10),(3,11),(5,12),(7,13),(9,14),(10,11),(11,12),(12,13),(13,14),(14,10),(11,14)],["Quarry Gate","West Shelf","North Pass","Summit Fork","East Shelf","South Spur","Ridge Camp"],[0,2,4,6,8,10,12],.22),
 "Terrain002": ([(-1050,-420),(-1130,330),(-615,930),(65,1250),(760,910),(1110,305),(1000,-450),(565,-1050),(-105,-1170),(-640,-900),(-640,125),(-205,550),(425,260),(315,-315),(-240,-425)],[(0,10),(2,11),(4,12),(6,13),(8,14),(10,11),(11,12),(12,13),(13,14),(14,10),(10,12)],["Slate Basin","Lookout","High Saddle","East Gate","Dry Falls","Relay Yard","Summit Camp"],[0,2,4,6,8,10,12],.17)
}

def point_along(nodes,edges,fraction):
 lengths=np.array([np.linalg.norm(nodes[b]-nodes[a]) for a,b in edges])
 pos=fraction*sum(lengths)
 for (a,b),length in zip(edges,lengths):
  if pos<=length:
   p=nodes[a]+(nodes[b]-nodes[a])*(pos/length)
   return [*np.round(p,2),round(math.degrees(math.atan2(*(nodes[b]-nodes[a])[::-1])),2)]
  pos-=length
 raise ValueError(fraction)

def cpp_pairs(points):
 return "{"+", ".join("{"+str(int(a))+", "+str(int(b))+"}" for a,b in points)+"}"

charts=[];roads=[];layouts={}
for key in [*MOUNTAINS,*CIRCUITS]:
 circuit=key in CIRCUITS
 if circuit:
  span,scale,mid,trace,names=CIRCUITS[key]
  nodes=(np.array(trace)-300)*span/600
  loop=[(i,(i+1)%len(nodes)) for i in range(len(nodes))]
  edges=list(loop);ids=[round(i*len(nodes)/7)%len(nodes) for i in range(7)]
  zs=1.9 if key=="SmallCircuit" else 2.5
 else:
  raw,chords,names,ids,zs=MOUNTAINS[key];nodes=np.array(raw,dtype=float)
  loop=[(i,(i+1)%10) for i in range(10)]
  edges=loop+chords;scale=1;mid=[0,0];span=4000
 nodes=np.round(nodes,2)
 # Preserve exact integer centimetres in the runtime graph and in level markers.
 cm=np.rint(nodes*100).astype(int)
 sites=sorted([(name,*cm[i].tolist()) for name,i in zip(names,ids)])
 charts.append("    {\n"+ "".join(f'        {{TEXT("{name}"), FVector({x}, {y}, 0)}},\n' for name,x,y in sites)+"    },")
 roads.append("    {"+cpp_pairs(cm)+", "+cpp_pairs(edges)+"},")
 slots=[point_along(nodes,loop,(i+.14)/10) for i in range(10)]
 if circuit:
  stops=[point_along(nodes,loop,(i+.83)/30)[:2] for i in range(30)]
 else:
  slots=[]
  # Five contested approaches distribute ten rigs across the mountain without isolating them.
  # The two lanes approach the same supply cache from opposite directions.
  for pair in range(5):
   a,b=loop[pair*2]; delta=nodes[b]-nodes[a]; axis=delta/np.linalg.norm(delta)
   across=np.array([-axis[1],axis[0]]); midpoint=nodes[a]+delta*.24
   angle=math.degrees(math.atan2(axis[1],axis[0]))
   for direction in (1,-1):
    pos=midpoint-direction*axis*52+across*direction*2
    slots.append([*np.round(pos,2),round(angle+(180 if direction<0 else 0),2)])
  stops=[]
  for a,b in edges:
   for t in (.24,.66):stops.append(np.round(nodes[a]*(1-t)+nodes[b]*t,2).tolist())
 layouts[key]=dict(nodes=nodes.tolist(),edges=edges,sites=sites,slots=slots,stops=stops,span=span,scale=scale,center=mid,zscale=zs)
 size=1024
 if not circuit:
  folder=ROOT/key
  colors=np.array(Image.open(folder/(key+"_2K_Color.jpg")).convert("RGB"))
  terrain=np.array(Image.open(folder/(key+"_Height_2017.png")),dtype=float)/65535
  (OUT/(key+".r16")).write_bytes(np.rint(terrain[::8,::8]*65535).astype("<u2").tobytes())
  def cropped(a):
   s=len(a);m=round((1-span/5000)*s/2)
   return np.flip(cv2.resize(a[m:s-m,m:s-m],(size,size)).swapaxes(0,1),axis=0)
  h=cropped(terrain);dy,dx=np.gradient(h)
  base=np.clip(cropped(colors)*.52+np.array([40,48,43])+np.clip((dy-dx)*9000,-30,30)[:,:,None],0,255).astype('uint8')
  contour=(np.mod(h,.025)<.0013);base[contour]=(base[contour]*.70).astype('uint8')
 else:
  base=np.full((size,size,3), (51,62,57) if key=="SmallCircuit" else (85,78,58),np.uint8)
 base=np.ascontiguousarray(base)
 for t in range(1,8):
  px=round(size*t/8);cv2.line(base,(px,0),(px,size),(83,89,80),1);cv2.line(base,(0,px),(size,px),(83,89,80),1)
 def project(p):return tuple(np.rint((np.array([p[1],-p[0]])/span+.5)*size).astype(int))
 for width,color in [(max(5,round(size* (27 if key=="SmallCircuit" else 14)/span))+2,(42,46,40)),(max(3,round(size*(25 if key=="SmallCircuit" else 11)/span)),(194,178,136))]:
  for a,b in edges:cv2.line(base,project(nodes[a]),project(nodes[b]),color,width,cv2.LINE_AA)
 Image.fromarray(base).save(OUT/("Atlas_"+key+".png"))
(OUT/"layouts.json").write_text(json.dumps(layouts,indent=1))
for name,lines in [("DownloadedCharts",charts),("DownloadedRoads",roads)]:
 (PROJECT/"Source/DustCircuit"/(name+".inl")).write_text("// Generated by Tools/DownloadedMaps/bake_routes.py\n"+"\n".join(lines)+"\n")

