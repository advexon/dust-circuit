"""Author original screened metal signage and a weathered service-bay paint mask."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
root=Path(sys.argv[1]); root.mkdir(parents=True,exist_ok=True)
def font(size,bold=False):
    return ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf" if bold else "C:/Windows/Fonts/bahnschrift.ttf",size)
rng=np.random.default_rng(36041)
canvas=Image.new("RGB",(1024,256),(32,47,49));d=ImageDraw.Draw(canvas)
d.rounded_rectangle((8,8,1015,247),radius=12,outline=(159,178,167),width=4)
d.rectangle((26,28,49,227),fill=(221,149,71))
d.text((78,26),"DISTRICT FLEET",font=font(36),fill=(209,153,75))
d.text((75,76),"SERVICE DEPOT",font=font(94,True),fill=(233,227,203))
d.line((79,190,943,190),fill=(158,171,163),width=2)
d.text((79,200),"MAINTENANCE   /   OPERATIONS",font=font(25),fill=(200,208,194))
for x in (21,1003):
 for y in (22,233):d.ellipse((x-5,y-5,x+5,y+5),fill=(125,130,121),outline=(15,20,20),width=2)
def age(img):
    a=np.asarray(img).astype('float32')
    h,w=a.shape[:2]
    grain=rng.normal(0,3.7,(h,w,1))
    speck=(rng.random((h,w))<.009)[:,:,None]
    return Image.fromarray(np.clip((a+grain)*(1-speck*.32),0,255).astype('uint8'))
age(canvas).save(root/"Enamel.jpg",quality=96)
tank=Image.new('RGBA',(1024,512),(0,0,0,0));dd=ImageDraw.Draw(tank)
dd.text((46,50),"PROCESS WATER",font=font(56,True),fill=(54,67,63,230))
dd.line((48,130,934,130),fill=(95,100,88,200),width=6)
dd.text((41,143),"T–07",font=font(180,True),fill=(53,65,62,235))
for i in range(6):dd.rectangle((54+i*66,402,92+i*66,430),fill=(183,114,45,215))
dd.text((520,397),"OPERATIONS",font=font(36),fill=(55,63,58,215))
tank.save(root/"TankStencil.png")
# RGBA: R bay markings, G asphalt coverage, B faded patch layer, A unused.
mask=Image.new('RGB',(1024,1024),(0,0,0));asp=Image.new('L',mask.size,0);paint=Image.new('L',mask.size,0);ad=ImageDraw.Draw(asp)
ad.rounded_rectangle((13,13,1010,1010),radius=38,fill=249)
pd=ImageDraw.Draw(paint)
for x in (85,288,491,694,897):
 pd.rectangle((x,87,x+5,421),fill=206);pd.rectangle((x,634,x+5,940),fill=175)
pd.line((85,86,902,86),fill=210,width=5);pd.line((85,940,902,940),fill=175,width=5)
for x in range(78,950,84):pd.rectangle((x,519,x+44,525),fill=180)
for x in range(90,250,23):pd.polygon(((x,108),(x+8,108),(x+43,163),(x+35,163)),fill=200)
coarse=np.asarray(Image.fromarray(rng.integers(0,255,(110,110),dtype=np.uint8)).resize(mask.size,Image.Resampling.BICUBIC)).astype(float)/255
wear=1-np.clip((coarse-.45)*1.8,0,.78)
wear*=np.where(rng.random((1024,1024))<.11,.16,1)
a=np.asarray(asp.filter(ImageFilter.GaussianBlur(9))).astype(float)
a=np.clip((a-22*(1-coarse))*1.08,0,255)
mask=Image.merge('RGB',(Image.fromarray((np.asarray(paint)*wear).astype('uint8')),Image.fromarray(a.astype('uint8')),Image.fromarray((coarse*255).astype('uint8'))))
mask.save(root/"BayMask.png")