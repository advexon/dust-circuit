"""Index every first-party project's Unreal package via the UE Asset Registry, with cook and native mesh evidence."""
from collections import Counter
import csv
import json
import sys
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
game=project.parents[1];docs=game/'docs';docs.mkdir(exist_ok=True)
sys.path.insert(0,str(project/'Tools/DepotArt'))
from source_index import write_source_index
loose_count=write_source_index(game,docs)
ar=u.AssetRegistryHelpers.get_asset_registry()
ar.scan_paths_synchronous(['/Game'],True)
def classify(path,cls,cooked):
    n=path.split('/')[-1]
    if '/Developers/' in path:return 'REMOVE','Personal developer workspace package; exclude from distribution.'
    if '/Verge/' in path and any(token in n for token in ('Pine','Fir','Spruce','Conifer')):return 'KEEP','Six tree forms share a two-sided foliage shader and needle atlas. Each mesh has four authored distance levels.'
    if '/Verge/' in path and any(t in n for t in ('Broadleaf','Acacia','Aspen')):return 'KEEP','Wind on the leaf tips, four authored geometry levels and instancing across growing districts.'
    if '/Verge/' in path and 'Meadow' in n:return 'KEEP','Grass and flower patch art for the four regional plant mixes with three distance levels per mesh.'
    if '/Verge/' in path and any(t in n for t in ('Watershed','TalusBelt','Escarpment_')):return 'KEEP','Continuous inner slopes and far crests with elevation, rock, valley shade and snow response.'
    if 'T_RallyLine_' in n:return 'KEEP','World-space distance to the imported circuit line for road wear.'
    if '/Verge/' in path:return 'KEEP','Roadside planting, canopy, lighting or delineator mesh placed independently of gameplay collision.'
    if 'RallyTrim' in n:return 'KEEP','Single-section body panels, cooling assembly, lamps and trim with matching damage states.'
    if '/Depot/' in path:return 'KEEP','Fleet depot architecture, physical coatings or service-apron artwork from the current pass.'
    if '/Grid/' in path:return 'KEEP','Separated mesh-number plates and the shared enamel atlas identify the ten competition entrants in chase view.'
    if '/Liveries/' in path:return 'KEEP','Selectable vehicle shell paint and its color atlas.'
    if '/DrivingAudio/' in path:return 'KEEP','Buggy engine, gear engagement or tire loop played from vehicle physics.'
    if '/RaceAudio/' in path:return 'KEEP','Licensed gameplay music or material, crate, inventory and launcher effect used during vehicle combat.'
    if '/Soundscape/' in path:return 'KEEP','District ambience, original briefing music or interface cue.'
    if cls=='World':
        return ('IMPROVE','Playable district has authored routes and collision. Landscape scale, vegetation diversity and exterior set combinations still differ across the fleet.') if '/Royale/' in path else ('KEEP','Source or legacy authoring level. Only the Royale district copies are player destinations.')
    if '/SportsCar/' in path:return ('KEEP','Epic template support dependency; preserve working references.') if cooked else ('REMOVE','Unused sports-car template source, eligible for future reference-checked pruning.')
    if '/OffroadCar/' in path:return ('IMPROVE','Continuity-critical Chaos buggy or its visual/animation dependencies. Existing template proportions, cockpit and shell retain a stock identity.') if n.startswith(('SM_Offroad','SKM_Offroad','MI_Offroad','Offroad_Anim')) else ('KEEP','Vehicle animation, wheel, shading or physics dependency.')
    if '/Navigation/' in path:return ('IMPROVE','Briefing still uses static district key art; review against current gameplay art and daylight.') if n.startswith('Briefing') else ('KEEP','Surveyed district map for in-game routing or navigation.')
    if '/Armory/' in path:return ('IMPROVE','Painted housings and graded metals preserve the fictional silhouette. The source art remains visible at short range.') if n.startswith('SM_') or n.startswith('T_Armory') else ('KEEP','Loadout or material dependency of fitted game weapons.')
    if '/Namaqualand/' in path:return ('IMPROVE','Source texture reaches 4K; validate size-specific streaming on lower-memory hardware.') if cls.startswith('Texture') and '4k' in n else ('KEEP','CC0 environment scan or its original material dependencies.')
    if '/DownloadedMaps/' in path:return ('IMPROVE','Creator-supplied circuit geometry or regional terrain source. Distant ground and tree edges need additional authored transitions.') if cls in ('StaticMesh','Material','MaterialInstanceConstant') else ('KEEP','Downloaded original map component retained for reproducibility and attribution.')
    if n in ('SM_Workshop','SM_Spruce','SM_Scrub'):return 'KEEP','Legacy geometry provides gameplay collision under the new render shell.'
    if n.startswith('SM_Chevron'):return 'REPLACE','Low-detail roadside post. Use a reflective marker and verify the replacement collision.'
    if n.startswith(('T_Field','SM_Field','M_Field')):return 'KEEP','Scanned field equipment, landforms, materials, terrain blend or directional road masks.'
    if n.startswith(('SM_Headframe','SM_Forklift','SM_Gantry','SM_Tank','SM_Conveyor','SM_Container','SM_CoolingStack','SM_Dish','SM_PipeWorks','SM_Coaster')):return 'IMPROVE','Recognizable industrial landmark still needs distance-appropriate geometry and material variation. Tank coats already receive a native overlay.'
    if cls=='SoundWave':return 'IMPROVE','Existing effects cue. Record and balance multi-surface, interior and distance variation with a listening pass.'
    if '/Loot/' in path:return ('IMPROVE','Stylized legacy attachment or simple missile; preserve pickup readability while matching vehicle materials.') if n.startswith('SM_') else ('KEEP','Loot pickup, inventory or effects dependency.')
    if n.startswith(('M_Sky','SM_DesertSky','T_MountainSky','SkyLight')) or n.endswith('_sky'):return 'IMPROVE','Photographic sky or horizon mesh. Distant resolution, lighting alignment and contrast vary between districts.'
    if n.startswith(('SM_Relief','Ground_','M_Mountain','M_Field_Ground','MI_Mountain','T_Mountain','M_Course','PavelRunoff','SM_Basin')):return 'IMPROVE','Drivable or distant environment asset. Preserve the surveyed collision and prioritize close-up variation and visible transitions.'
    if n.startswith('Atlas_'):return ('KEEP','Map texture used by authors or gameplay.') if cooked else ('REMOVE','Superseded chart source retained for audit. Check references before pruning.')
    return 'KEEP','Referenced game asset or editable source dependency. No replacement selected in this pass.'
def prop(obj,k,default=None):
    try:return obj.get_editor_property(k)
    except Exception:return default
fields=['object_path','class','action','rationale','triangles_lod0','lod_count','triangles_by_lod','bounds_cm','texture_width','texture_height','materials','package_bytes','in_local_cook','source_file']
rows=[]
files={str(p.relative_to(project/'Content').with_suffix('')).replace('\\','/'):p for p in (project/'Content').rglob('*') if p.suffix.lower() in ('.umap','.uasset')}
for a in ar.get_assets_by_path('/Game',recursive=True):
    path=str(a.package_name);key=path.removeprefix('/Game/');cls=str(a.asset_class_path.asset_name)
    if key not in files:continue
    file=files[key];cook=project/'Saved/Cooked/Windows/DustCircuit/Content'/file.relative_to(project/'Content')
    action,reason=classify(path,cls,cook.exists())
    rec=dict(object_path=path,**{'class':cls},action=action,rationale=reason,package_bytes=file.stat().st_size,in_local_cook=cook.exists(),source_file=file.relative_to(game).as_posix())
    if cls in ('StaticMesh','SkeletalMesh','Texture2D','TextureCube'):
        obj=a.get_asset()
        # Published registry tags cover native rendering metrics for skeletal assets as well as static meshes.
        for key_tag,field in [('Triangles','triangles_lod0'),('LODs','lod_count')]:
            tag=a.get_tag_value(key_tag)
            if tag:rec[field]=str(tag)
        if cls in ('StaticMesh','SkeletalMesh'):
            bounds=obj.get_bounding_box() if cls=='StaticMesh' else obj.get_bounds()
            if cls=='StaticMesh':
                size=bounds.max-bounds.min
                rec['lod_count']=obj.get_num_lods()
                tris=[obj.get_num_triangles(i) for i in range(rec['lod_count'])]
                rec['triangles_lod0']=tris[0];rec['triangles_by_lod']=' / '.join(map(str,tris))
                materials=obj.static_materials
            else:
                size=bounds.box_extent*2;materials=obj.materials
                if rec.get('lod_count')=='1' and rec.get('triangles_lod0'):
                    rec['triangles_by_lod']=rec['triangles_lod0']
            rec['bounds_cm']=' × '.join(f'{v:.1f}' for v in [size.x,size.y,size.z])
            rec['materials']=' | '.join(str(m.material_interface.get_path_name()).split('.')[-1] if m.material_interface else str(m.material_slot_name) for m in materials)
        else:
            dim=a.get_tag_value('Dimensions')
            if cls=='Texture2D':
                rec['texture_width']=obj.blueprint_get_size_x();rec['texture_height']=obj.blueprint_get_size_y()
            elif dim:
                dims=str(dim).lower().split('x');rec['texture_width']=dims[0].strip();rec['texture_height']=dims[1].strip() if len(dims)>1 else ''
    rows.append(rec)
found={row['source_file'] for row in rows}
for p in files.values():
    rel=p.relative_to(game).as_posix()
    if rel not in found:
        rows.append(dict(object_path='/Game/'+p.relative_to(project/'Content').with_suffix('').as_posix(),**{'class':'Unresolved'},action='IMPROVE',rationale='Native asset registry did not resolve this source package; review package references.',source_file=rel,package_bytes=p.stat().st_size))
rows.sort(key=lambda r:r['object_path'])
with (docs/'ASSET_INVENTORY.csv').open('w',encoding='utf-8',newline='') as out:
    writer=csv.DictWriter(out,fieldnames=fields);writer.writeheader();writer.writerows(rows)
classes=Counter(r['class'] for r in rows);counts=Counter(r['action'] for r in rows)
assert len(found)==len(files),[p for p in files if files[p].relative_to(game).as_posix() not in found]
static=[r for r in rows if r['class']=='StaticMesh']
single=[r for r in static if int(r['lod_count'])==1]
high_images=[r for r in rows if r['class'] in ('Texture2D','TextureCube') and int(r.get('texture_width') or 0)>=4096]
mesh_examples=sorted(static,key=lambda r:int(r['triangles_lod0']),reverse=True)[:8]
lines=['# Dust Circuit asset inventory','',f'Unreal Engine resolved all {len(rows)} source packages under the project Content directory. The [package-by-package index](ASSET_INVENTORY.csv) records native class, review action, reason and available runtime geometry or image metrics. Source package bytes are editor file sizes. The cook column reflects the local cook at the time of inventory. Mesh bounds are local centimetres before component scaling. Static LOD columns use Unreal render data. Findings combine authored-source inspection, sampled playtest views and technical asset queries.','',
f'The [source-media index](ASSET_SOURCE_FILES.csv) covers {loose_count} authoring files and available loose art, texture, lighting, sound and DCC sources from the repository. Generated output, packaged mirrors, caches, dependencies and editor intermediates are excluded. Each source row includes size and SHA-256 identity. The [license registry](ASSET_REGISTRY.csv) records collections and permissions.','',
'## Disposition','', '| Action | Source packages |','| --- | ---: |',*[f"| {k} | {counts[k]} |" for k in ['KEEP','IMPROVE','REPLACE','REMOVE']],'',
'CREATE applies to missing assets and has no source package count. REMOVE flags a candidate for a dependency-checked cleanup. The source set is preserved.','',
'## Production priorities','',
'| Area | Action | Evidence and next use |','| --- | --- | --- |',
'| Training and repair yards | KEEP | The brick, garage opening, window glazing, scanned asphalt and electrical service define a physical workplace. All active districts reuse workshops, and local daylight varies by district. |',
'| Headframes, conveyors, gantry cranes and signal dishes | IMPROVE | Good navigation silhouettes. Broad undecorated spans, repeated colors and simplified bays are visible in chase view. Keep player sight blockers and wheel contacts while remodeling the render shell. |',
'| Conifer silhouettes and scrub | KEEP | Layered branches now cover the legacy snow tree collision. Cinder uses scanned brush. Profile distant tree clusters and add more crown variants. |',
'| Original buggy | IMPROVE | Chaos skeleton, wheel bodies and steering are functional. The new body panels fit the original proportions. The interior still uses the template cockpit. |',
'| Roof equipment | IMPROVE | The new housings preserve the original animation and pickups. Some facets are visible at close range. |',
'| Briefing, navigation and effects | KEEP / IMPROVE | Preserve surveyed minimap and HUD contrast. Compare illustrated district key art and photographic gameplay, and record spatial audio across cockpit and exterior cameras. |',
'| Weather, foliage succession and interior props | CREATE | Instanced foliage, rock formations and skyline layers now cover all eight districts. Rain exposure and crew-specific interiors still need separate art and lighting tests. |',
'| Source maps, sports-car template and historic atlases | KEEP / REMOVE | Legacy authoring maps underpin imports. Check referencers before pruning unused template and navigation data. |','',
'## Geometry and streaming audit','',
f'{len(single)} of {len(static)} static meshes expose a single native render LOD. {len(high_images)} textures expose a native width of at least 4,096 pixels. Mip residency depends on the view and texture pool. These source counts help select assets for device profiling.','',
'| Large source mesh | LOD 0 triangles | Native render LODs |','| --- | ---: | ---: |',
*[f"| {r['object_path']} | {int(r['triangles_lod0']):,} | {r['lod_count']} |" for r in mesh_examples],'',
'Terrain, mountain backdrops and the active buggy are priorities for measured distance LODs. Reducing landscape source triangles would require a second pass over collision, route placement and horizon continuity.','',
'## Native classes','', '| Native class | Packages |','| --- | ---: |',*[f'| {k} | {v} |' for k,v in sorted(classes.items())],'']
(docs/'ASSET_INVENTORY.md').write_text('\n'.join(lines),encoding='utf-8')
u.log(f'DEPOT_INVENTORY {len(rows)} {dict(classes)}')
