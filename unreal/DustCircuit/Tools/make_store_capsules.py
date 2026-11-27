"""Lay out Dust Circuit's existing cover illustration and wordmark for the Steam store and library."""
from pathlib import Path
from base64 import b64encode
from io import BytesIO
import subprocess
from shutil import copyfile
from PIL import Image
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.boundsPen import BoundsPen

project=Path(__file__).resolve().parents[1]
game=project.parents[1]
stage=project/'Saved/Authoring/capsule-svg'
dest=game/'output/steam-candidate/artwork'
stage.mkdir(parents=True,exist_ok=True);dest.mkdir(parents=True,exist_ok=True)
font=TTFont(game/'node_modules/@fontsource/barlow-condensed/files/barlow-condensed-latin-800-italic.woff')
glyphs=font.getGlyphSet()
def word(text):
    path=SVGPathPen(glyphs);bounds=BoundsPen(glyphs);pen_x=0
    for ch in text:
        glyph=glyphs[font.getBestCmap()[ord(ch)]]
        for pen in [path,bounds]:glyph.draw(TransformPen(pen,(1,0,0,1,pen_x,0)))
        pen_x+=glyph.width-13
    return path.getCommands(),bounds.bounds
def line(text,x,y,height,fill):
    path,(left,bottom,right,top)=word(text)
    scale=height/(top-bottom)
    return f'<path transform="translate({x-left*scale} {y+top*scale}) scale({scale} {-scale})" d="{path}" fill="{fill}" stroke="#1c1c19" stroke-width="13" stroke-linejoin="round" paint-order="stroke fill"/>'
def logo(x,y,width):
    _,(l,b,r,t)=word('CIRCUIT')
    height=width*(t-b)/(r-l)
    return line('DUST',x,y,height,'#fff5df')+line('CIRCUIT',x,y+height*1.06,height,'#ffb144')
with Image.open(game/'assets/cinder-basin.webp') as im:
    pixel=BytesIO();im.convert('RGB').save(pixel,format='JPEG',quality=96)
    embedded=b64encode(pixel.getvalue()).decode()
def backdrop(w,h,portrait,hero=False):
    # Preserve the buggy's forward wheel and cage in the narrow frames.
    scale=max(w/1672,h/941)
    iw,ih=1672*scale,941*scale
    dx=(w-iw)*(.69 if portrait else .5);dy=(h-ih)*(.56 if hero else .5)
    art=f'<image x="{dx}" y="{dy}" width="{iw}" height="{ih}" xlink:href="data:image/jpeg;base64,{embedded}"/>'
    if hero:return art
    stops='<stop stop-color="#101818" stop-opacity=".89"/><stop offset=".47" stop-color="#131719" stop-opacity=".29"/><stop offset=".84" stop-color="#131719" stop-opacity="0"/>'
    direction='x2="0%" y2="100%"' if portrait else 'x2="100%" y2="0%"'
    return art+f'<defs><linearGradient id="shade" x1="0%" y1="0%" {direction}>{stops}</linearGradient></defs><rect width="{w}" height="{h}" fill="url(#shade)"/>'
sizes={'store-header':(920,430),'store-small':(462,174),'store-main':(1232,706),'store-vertical':(748,896),
       'library-capsule':(600,900),'library-header':(920,430),'library-hero':(3840,1240),'library-logo':(1280,720)}
for name,(w,h) in sizes.items():
    portrait=h>w
    if name=='library-logo':
        body=logo(20,23,1235)
    else:
        body=backdrop(w,h,portrait,name=='library-hero')
        if name!='library-hero':
            if portrait:body+=logo(w*.075,h*.065,w*.77)
            else:
                width=w*(.46 if name=='store-small' else .42)
                _,(l,b,r,t)=word('CIRCUIT');lh=width*(t-b)/(r-l)
                body+=logo(w*.053,(h-2.06*lh)*.54,width)
    svg=f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{w}" height="{h}" viewBox="0 0 {w} {h}">{body}</svg>'
    (stage/(name+'.svg')).write_text(svg,encoding='utf-8')
# npm install @resvg/resvg-js --prefix Saved/Authoring/model-tools
renderer=project/'Saved/Authoring/model-tools/node_modules/@resvg/resvg-js'
js="const fs=require('node:fs'); const {Resvg}=require(process.argv[1]); const r=new Resvg(fs.readFileSync(process.argv[2])); fs.writeFileSync(process.argv[3],r.render().asPng());"
for name,(w,h) in sizes.items():
    target=dest/(name+'.png')
    subprocess.run(['node','-e',js,str(renderer),str(stage/(name+'.svg')),str(target)],check=True)
    with Image.open(target) as image:
        assert image.size==(w,h)
        if name=='library-logo':assert image.mode=='RGBA' and image.getchannel('A').getextrema()==(0,255)

# Steam presents the same mark as a Windows shortcut and a square JPEG in the community.
icon = game / 'assets/circuit.ico'
copyfile(icon, dest / 'client-icon.ico')
with Image.open(icon) as image:
    mark = image.convert('RGBA').resize((184, 184), Image.Resampling.LANCZOS)
    background = Image.new('RGB', mark.size, '#151b1b')
    background.paste(mark, mask=mark.getchannel('A'))
    background.save(dest / 'app-icon.jpg', quality=96, subsampling=0)
