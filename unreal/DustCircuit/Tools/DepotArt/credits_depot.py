"""Emit acquisition provenance for the CC0 source inputs and original derived artwork."""
import csv,json
from pathlib import Path
project=Path(__file__).resolve().parents[2]
game=project.parents[1]
source=game/'assets/depot/source'
docs=game/'docs';docs.mkdir(exist_ok=True)
rows=[]
for path in sorted(source.iterdir()):
    m=json.loads((path/'metadata.json').read_text())
    manifest=json.loads((path/'manifest.json').read_text())
    asset=path.name
    src='https://polyhaven.com/a/'+asset
    if asset=='modular_factory_facade':use='Assembled warehouse brick walls, glazed modules, metal loading doors and cornice'
    elif asset=='modular_electricity_poles':use='Electrical transformer, mast, insulators and terminals attached to depot'
    elif asset=='utility_box_02':use='Weathered service cabinet at depot rear'
    elif asset=='worn_asphalt':use='Worn service-apron surfacing and roughness'
    else:use='Roof and tank-coating detail'
    from PIL import Image
    sample=next((p for p in path.rglob('*.jpg') if '_diff' in p.name.lower() or 'diffuse' in p.name.lower()),None)
    size=' × '.join(map(str,Image.open(sample).size)) if sample else 'See file manifest'
    rows.append({'Asset name':m['name'],'Creator':', '.join(m['authors']),'Source URL':src,'License':'CC0 1.0 (https://polyhaven.com/license)','Acquisition date':'2026-11-27','Cost':'USD 0','UE compatibility':'Unreal Engine 5.5.1 Windows, glTF/Blender to FBX or native Texture2D','Texture resolution':size,'Polygon count':str(m.get('polycount','N/A, texture')),'LOD availability':'Integrated into four-level workshop render mesh' if m['type']==2 else 'Texture mip chains','Installation status':use+' in /Game/DustCircuit/Depot','Attribution requirements':'No credit required under CC0. Artist and source credited in the Windows environment credits.'})
with (docs/'environment-sources.csv').open('w',encoding='utf-8-sig',newline='') as f:
    writer=csv.DictWriter(f,list(rows[0].keys()));writer.writeheader();writer.writerows(rows)
credits=game/'assets/rally/CREDITS.txt'
s=credits.read_text(encoding='utf-8-sig')
line='District fleet workshop, aprons and storage-vessel finish'
if line not in s:
    s=s.rstrip()+'\n\n'+line+'\n'
    for r in rows:s+=r['Asset name']+' — '+r['Creator']+' (Poly Haven, CC0)\n'+r['Source URL']+'\n'
    credits.write_text(s,encoding='utf-8')
print([r['Asset name'] for r in rows])
text="DUST CIRCUIT / DISTRICT FLEET DEPOTS\n\n"+line+"\n"
for row in rows:
    text+=row["Asset name"]+" - "+row["Creator"]+" (Poly Haven, CC0 1.0)\n"+row["Source URL"]+"\n"
text+="https://polyhaven.com/license\nAssembled and optimized for Dust Circuit. Signage and service markings are original artwork.\n"
(game/"assets/depot/CREDITS.txt").write_text(text,encoding="utf-8")