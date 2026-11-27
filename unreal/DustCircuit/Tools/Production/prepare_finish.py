"""Bake a portable, linear detail mask from the licensed rusty painted metal scan."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter
root=Path(__file__).resolve().parents[4]
src=root/"assets/rally"
def channel(name,mode):
    with Image.open(src/name) as image:
        return np.asarray(image.convert(mode).resize((512,512),Image.Resampling.LANCZOS),dtype=np.float32)/255.
def microdetail(values):
    # Exclude the full-size panels and streaks in the scan. They dwarf the gun housing.
    gray=Image.fromarray(np.uint8(np.clip(values*255,0,255)))
    local=np.asarray(gray.filter(ImageFilter.GaussianBlur(2.2)),dtype=np.float32)/255.
    return np.clip(.5+(values-local)*2.4,.20,.80)

rgb=channel("steel-color.webp","RGB")
tone=microdetail(rgb @ np.array([.2126,.7152,.0722]))
rough=microdetail(channel("steel-rough.webp","L"))
chips=np.clip((tone-.65)*4.,0,.34)*np.clip((rough-.52)*4.,0,1)
packed=np.uint8(np.rint(np.dstack([tone,rough,chips])*255))
Image.fromarray(packed).save(root/"assets/weapon-art/worked-metal.png",optimize=True)