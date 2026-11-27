"""Convert the shipped environment scans into Unreal import sources (requires Pillow)."""
from pathlib import Path
from PIL import Image, ImageOps

project = Path(__file__).resolve().parents[1]
source = project.parents[1] / "assets/rally"
stage = project / "Saved/Authoring"
stage.mkdir(parents=True,exist_ok=True)
# Grade photographed albedo in sRGB to keep desert sand and sandstone distinct.
palette = {
    "cinder-color": ("#32201c","#b88d63","#edd7ad"),
    "riverbed": ("#342822","#9e856b","#d4bc98"),
    "ridge": ("#542c24","#ad6f52","#e0aa7d"),
    "boulder_01-color": ("#412b27","#ad795d","#e7c49d"),
    "namaqualand_boulder_02-color": ("#42291e","#aa7150","#e0ad85"),
}
names = list(palette) + ["cinder-normal","cinder-rough","boulder_01-normal","namaqualand_boulder_02-normal","cinder-sky"]
for name in names:
    with Image.open(source / (name+".webp")) as original:
        image = original.convert("RGB")
    if name in palette:
        low,mid,high = palette[name]
        tinted = ImageOps.colorize(ImageOps.grayscale(image), low, high, mid=mid)
        image = Image.blend(image,tinted,.77)
    image.save(stage / (name.replace("-","_")+".png"))
