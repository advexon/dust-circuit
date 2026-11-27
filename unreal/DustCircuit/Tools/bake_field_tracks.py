"""Bake route wear, vehicle ruts and faded loading marks in geographic coordinates."""
import json
import math
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

root=Path(__file__).resolve().parents[1]
stage=root/'Saved/Authoring/districts'
out=root.parents[1]/'assets/field'
out.mkdir(exist_ok=True,parents=True)
N=4096
def pixel(p):return tuple(round((v/2400+.5)*N) for v in p)
def bake(key,yaw,seed):
    data=json.loads((stage/(key+'.json')).read_text())
    masks=[Image.new('L',(N,N)) for _ in range(3)]
    area,rut,paint=[ImageDraw.Draw(i) for i in masks]
    rng=np.random.default_rng(seed)
    def line(layer,points,width,strength):
        layer.line([pixel(p) for p in points],fill=int(strength),width=max(1,round(width*N/2400)),joint='curve')
    def track(points,width,strength):
        line(area,points,width,strength)
        for sign in (-1,1):
            path=[]
            for i,(x,y) in enumerate(points):
                px,py=points[max(0,i-1)];qx,qy=points[min(len(points)-1,i+1)]
                dx,dy=qx-px,qy-py;d=math.hypot(dx,dy)
                path.append((x-sign*dy/d*.96,y+sign*dx/d*.96))
            line(rut,path,.50,170 if key=='relay' else 150)
    for a,b in data['routes']:
        dx,dy=b[0]-a[0],b[1]-a[1];length=math.hypot(dx,dy)
        nx,ny=-dy/length,dx/length;count=math.ceil(length/3)
        path=[(a[0]+dx*t/count,a[1]+dy*t/count) for t in range(count+1)]
        line(area,path,12.5,214)
        for side in (-1,1):
            worn=[]
            phase=rng.uniform(0,6.28)
            for j,(x,y) in enumerate(path):
                w=side*2.5+.3*math.sin(j*.18+phase)+.2*math.sin(j*.047+phase)
                worn.append((x+w*nx,y+w*ny))
            track(worn,3.6,238)
        if key=='port':
            for j in range(2,count-2,6):line(paint,path[j:j+3],.42,190)
    for i,(_,sx,sy) in enumerate(data['sites']):
        angle=math.radians(yaw+(0 if key=='port' else i*43));c,s=math.cos(angle),math.sin(angle)
        def local(x,y):return (sx+x*c-y*s,sy+x*s+y*c)
        area.polygon([pixel(local(x,y)) for x,y in [(-61,-8),(-42,-19),(-21,-30),(54,-34),(62,-20),(52,10),(28,24),(-24,19),(-52,7)]],fill=189)
        track([local(x,1.9*math.sin((x+45)/16)) for x in range(-82,70,2)],6.5,232)
        track([local(-40+j*2,-1.2-min(12,j*.6)+2*math.sin(j/8)) for j in range(40)],5.2,225)
        if key=='port':
            for v in [-13,-8,8,13]:line(paint,[local(-46,v),local(-14,v)],.55,223)
            for j in range(7):line(paint,[local(-43+j*4,-13),local(-41+j*4,-9)],.4,213)
    # Uneven shoulders and patchy paint use independent metre- and centimetre-scale wear.
    coarse=lambda k:np.asarray(Image.fromarray(rng.integers(0,255,(k,k),dtype=np.uint8)).resize((N,N),Image.Resampling.BILINEAR),dtype=np.float32)/255
    noise=coarse(530)*.52+coarse(88)*.34+rng.random((N,N),dtype=np.float32)*.14
    channels=[]
    for image,radius,factor in zip(masks,[1.9,.42,.29],[.73,.39,.34]):
        v=np.asarray(image.filter(ImageFilter.GaussianBlur(radius)),dtype=np.float32)
        channels.append(Image.fromarray(np.uint8(v*(factor+(1-factor)*noise))))
    result=Image.merge('RGB',channels)
    result.save(stage/(key+'-tracks.png'),optimize=True)
    result.save(out/(key+'-tracks.webp'),lossless=True,method=4)
    print(key,flush=True)
for key,yaw,seed in [('cinder',12,811),('relay',95,812),('port',0,813),('caldera',53,814)]:bake(key,yaw,seed)
