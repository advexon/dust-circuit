"""Render the mountain surveys from source elevation and load the creators' circuit views."""
from pathlib import Path
import cv2
import numpy as np
from PIL import Image, ImageOps

project=Path(__file__).resolve().parents[2]
out=project/"Saved/DistrictExpansion"
maps=project.parents[1]/"assets/maps"
for key in ("Terrain001","Terrain002"):
    folder=maps/key
    h=cv2.resize(np.array(Image.open(folder/(key+"_Height_2017.png")),dtype=np.float32)/65535,(480,480))
    c=cv2.resize(np.array(Image.open(folder/(key+"_2K_Color.jpg")).convert("RGB")),(480,480)).astype(float)
    dy,dx=np.gradient(h)
    c=np.uint8(np.clip(c*(1.05+np.clip((dx-dy)*24,-.48,.44))[:,:,None],0,255))
    if key=="Terrain002":h=np.rot90(h);c=np.rot90(c)
    w,H=1536,864
    img=np.zeros((H,w,3),np.uint8)
    for row in range(H):
        t=min(1,row/450)
        img[row]=np.array([87,137,170])*(1-t)+np.array([195,207,202])*t
    # Distant terrain draws first. Each column samples the actual colored relief.
    for j in range(479,-1,-1):
        depth=j/479
        width=1.08+depth*.9
        idx=np.clip(((np.arange(w)/w-.5)/width+.5)*479,0,479).astype(int)
        y=np.clip(((1-depth)**1.7*.99+.49-h[j,idx]*(.53-.18*depth))*H,0,H).astype(int)
        col=c[j,idx]*(1-depth*.30)+np.array([170,186,185])*depth*.30
        for x in range(w):
            cv2.line(img,(x,int(y[x])),(x,H-1),tuple(float(v) for v in col[x]),1)
    Image.fromarray(img).save(out/("Briefing_"+key+".png"))
for key,file in [("OsmicRally","Osmic-Rally/racetrack.jpg"),("SmallCircuit","Pavel-Small-Circuit/Preview.png")]:
    ImageOps.fit(Image.open(maps/file).convert("RGB"),(1536,864),method=Image.Resampling.LANCZOS).save(out/("Briefing_"+key+".png"))

