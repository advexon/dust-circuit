"""Bake die-cut competition number graphics from the existing Roboto font and the licensed metal scan."""
import argparse
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont,ImageEnhance
import numpy as np

drivers=[(7,"RIG 07"),(12,"SIDEWINDER"),(19,"DUST DEVIL"),(24,"COPPERHEAD"),(31,"SWITCHBACK"),
         (38,"GRIT"),(46,"REDLINE"),(53,"DRIFTER"),(64,"SCORCH"),(72,"JACKAL")]
def make(engine,game):
    fonts=engine/"Engine/Content/Slate/Fonts"
    bold=ImageFont.truetype(str(fonts/"Roboto-BlackItalic.ttf"),177)
    small=ImageFont.truetype(str(fonts/"Roboto-BoldCondensedItalic.ttf"),29)
    print_face=ImageFont.truetype(str(fonts/"Roboto-BoldCondensed.ttf"),19)
    atlas=Image.new("RGB",(2048,1024),(28,30,29))
    src=Image.open(game/"assets/rally/steel-rough.webp").convert("L").resize((512,256))
    accents=[(222,163,56),(143,184,172),(220,151,119),(170,127,101),(173,175,149)]
    for i,(number,driver) in enumerate(drivers):
        tile=Image.new("RGB",(512,256),(33,40,40));d=ImageDraw.Draw(tile)
        accent=accents[i%len(accents)]
        edge=[(15,36),(37,14),(478,14),(496,30),(496,218),(474,241),(33,241),(15,220)]
        d.polygon(edge,fill=(64,71,69),outline=(160,157,142),width=3)
        inner=[(21,38),(40,20),(476,20),(490,34),(490,216),(472,235),(36,235),(21,217)]
        d.polygon(inner,fill=(37,44,44))
        d.polygon([(38,27),(187,27),(172,45),(24,45)],fill=accent)
        d.text((46,170),f"{number:02d}",font=bold,fill=(224,221,201),anchor="ls",stroke_width=0)
        d.text((44,219),driver,font=small,fill=(224,221,201),anchor="ls")
        d.line((320,75,455,75),fill=accent,width=4)
        d.text((453,103),"DUST CIRCUIT",font=print_face,fill=(198,194,177),anchor="rs")
        for x,y in [(34,58),(474,37),(34,212),(470,213)]:
            d.ellipse((x-4,y-4,x+4,y+4),fill=(147,143,125),outline=(68,70,61))
            d.line((x-2,y+1,x+2,y-1),fill=(62,63,56))
        wear=np.asarray(src,dtype=float)/255
        pix=np.asarray(tile,dtype=float)*(.91+.13*wear[:,:,None])
        atlas.paste(Image.fromarray(np.uint8(np.clip(pix,0,255))),((i%4)*512,(i//4)*256))
    dst=game/"assets/vehicle-art";dst.mkdir(parents=True,exist_ok=True)
    atlas.save(dst/"grid-plates.png",optimize=True)
if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--engine",type=Path,required=True)
    make(parser.parse_args().engine,Path(__file__).resolve().parents[4])