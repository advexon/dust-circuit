"""Cross-reference acquired packs with the measured UE package inventory and retained credits."""
import ast,csv,json,re
from pathlib import Path
project=Path(__file__).resolve().parents[2]
game=project.parents[1]
docs=game/"docs"
def table(path):
    with path.open(encoding="utf-8-sig",newline="") as file:return list(csv.DictReader(file))
inventory=table(docs/"ASSET_INVENTORY.csv")
new_env=table(docs/"environment-sources.csv")
columns=list(new_env[0])
rows=[]
known="Predates 0.10; exact acquisition date unrecorded"
cc0="CC0 1.0 Universal"
def add(name,creator,url,license,token="",date=known,cost="USD 0",status="Installed in Unreal project",credit="Credit retained in game",texture="",poly="",lod=""):
    keys=token.lower().split("|") if token else []
    items=[r for r in inventory if any(k in r["object_path"].lower() for k in keys)]
    sizes=sorted({r['texture_width']+" x "+r['texture_height'] for r in items if r['texture_width'] and r['texture_height']})
    models=[r for r in items if r['triangles_lod0']]
    tris=sorted({int(r['triangles_lod0']) for r in models})
    levels=sorted({int(r['lod_count']) for r in models if r['lod_count']})
    if not texture: texture=", ".join(sizes) or "See package inventory / texture not applicable"
    if not poly: poly=" to ".join(str(x) for x in sorted(set([tris[0],tris[-1]])))+" per matched native LOD0" if tris else "Not a measured mesh"
    if not lod: lod=", ".join(map(str,levels))+" native LOD levels" if levels else "Not applicable or not recorded"
    rows.append(dict(zip(columns,[name,creator,url,license,date,cost,"UE 5.5.1 Windows",texture,poly,lod,status,credit])))
aliases={"goegap":"skylight_cinder","horn-koppe_snow":"skylight_relay","kloofendal_48d_partly_cloudy_puresky":"skylight_port","sunset_in_the_chalk_quarry":"skylight_caldera","gravelly_sand":"cinder_color","snow_02":"relay_color","asphalt_04":"port_color","gravel_floor_04":"caldera_color","rusty_painted_metal":"t_workedmetal","namaqualand_boulder_02":"namaqualand_boulder_02","boulder_01":"boulder_01","dry_riverbed_rock":"riverbed","rock_face_03":"ridge"}
for node in ast.walk(ast.parse((project/"Tools/prepare_field_scans.py").read_text('utf8'))):
    if isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='models' for t in node.targets):
        for alias,(slug,*_) in ast.literal_eval(node.value).items():aliases[slug]="field_"+alias
credits=(game/"assets/rally/CREDITS.txt").read_text('utf8').splitlines()
for line_idx,line in enumerate(credits):
    if line.startswith("https://polyhaven.com/a/") and line not in {r["Source URL"] for r in new_env}:
        name,creator=credits[line_idx-1].split(" - ",1)
        slug=line.rsplit("/",1)[1]
        add(name,creator,line,cc0,aliases.get(slug,""),credit="CC0. Attribution retained in Credits/Environment.txt")
add("Namaqualand Environment and Asset Pack","Poly Haven","https://www.fab.com/listings/295ed897-fe78-4711-a583-d9b80fde554a",cc0,"/namaqualand/",credit="CC0. Retain source attribution for the scan collection.")
add("3DEP terrain relief, Canyonlands / Mount Rainier / Mount St. Helens","U.S. Geological Survey","https://www.usgs.gov/3d-elevation-program","USGS public domain elevation data","sm_relief_","2026-11-18",credit="Credit USGS as data source. Terrain was rescaled and adapted.")
for n in ("Terrain001","Terrain002"):
    add(n,"ambientCG","https://ambientcg.com/a/"+n,cc0,"/downloadedmaps/"+n,credit="CC0. Credit retained in Credits/Environment.txt.")
add("Race Track / Osmic Rally","Ville Seppanen (Osmic)","https://opengameart.org/content/race-track","CC BY 3.0","/osmicrally/",credit="Name author, license and adaptations. Windows Credits/Environment.txt includes these.")
add("Small Race Track / Pavel Circuit","Lucian Pavel","https://opengameart.org/content/small-race-track",cc0,"/smallcircuit/")
add("Modular Race Track","DemonioPuerto","https://opengameart.org/content/race-track-0",cc0,status="Source library only, outside playable roster")
add("Game-Ready Wooden Crate","Scary Monkey Incorporated","https://www.fab.com/listings/f756d4f5-857a-43dc-acc5-f0c173023ba5","CC BY 4.0","mysterycrate|supplywood|supplycrate",credit="Name author and license; document changes. See Credits/CREDITS.txt.",texture="1024 x 1024 adaptations")
for item in json.loads((game/"assets/weapon-art/marketplace-sources.json").read_text('utf8')):
    key="sm_standard|sm_repeater|sm_scatter" if "Polynest" in item["creator"] else "sm_launcher" if item["usedInGame"] else ""
    add(item["title"],item["creator"],item["listing"],item["license"],key,item["acquired"],status="Fitted and cooked" if item["usedInGame"] else "Evaluated, excluded from game",credit="See Credits/Armory.txt and the linked license",texture="Source colour palette and 512 x 512 shared scan detail" if item['usedInGame'] else "Not imported")
add("Starter Kit FPS","Kenney","https://github.com/KenneyNL/Starter-Kit-FPS/tree/185fd2326d74a5cf858cffc616f87cf9696f9cc0",cc0,status="Legacy weapon source in project",credit="CC0. Credit retained in Credits/CREDITS.txt.")
add("Chaos vehicle template assets, off-road buggy, sports car, demonstration level, controls and example content","Epic Games","https://dev.epicgames.com/documentation/en-us/unreal-engine/vehicle-template-in-unreal-engine","Epic Unreal Engine EULA, Examples/engine content as applicable","/vehicles/|/vehicletemplate/",status="Buggy rig/materials in use. Other template packages retained for authoring.",credit="Epic branding/copyright obligations per Unreal Engine EULA. Use as part of licensed project.")
add("Roboto font, bundled engine version","Christian Robertson / Google","https://github.com/googlefonts/roboto","Apache License 2.0",date=known,texture="Vector font; grid print baked into 2048 x 1024 atlas",status="Existing engine UI font and rasterized fleet graphics",credit="Credits/Fleet.txt and Roboto-LICENSE.txt")
add("Foundry, Breakwater, Alpine and Night Signal buggy liveries and five garage portraits",
    "Dust Circuit / Epic Games vehicle template",
    "https://dev.epicgames.com/documentation/en-us/unreal-engine/vehicle-template-in-unreal-engine",
    "Dust Circuit paint graphics and renders over licensed Epic vehicle-template assets",
    "/liveries/|/t_garageportrait", date="2026-11-28", cost="Produced in-house",
    status="Painted UV atlases and material instances for the race buggy. Studio portraits used by the garage.",
    credit="See Credits/Fleet.txt for paint, portrait and vehicle provenance. Fitted equipment is credited in Credits/Armory.txt.")
add("Race start, storm, victory and finish cues", "Dust Circuit", "unreal/DustCircuit/Tools/Production/author_match_cues.py",
    "Original synthesized audio", date="2026-12-13", cost="Produced in-house",
    status="Five stereo sound effects in /Game/DustCircuit/Soundscape", credit="Generated in-house from original synthesis code.",
    texture="Audio recording", poly="Not applicable", lod="Not applicable")
add("Granite Pass, Slate Highlands, Osmic Rally and Pavel Circuit district cards", "Dust Circuit with OpenAI ImageGen",
    "output/pc-0.14/garage/district-art.json", "Original generated artwork", date="2026-12-13", cost="Produced in-house",
    status="Briefing, district loading screen and results background", credit="Source images in assets/briefing.",
    texture="See ASSET_INVENTORY.csv", poly="Not applicable", lod="Not applicable")
rows.extend(new_env)
add("Darkness Road (165 BPM)", "MintoDog", "https://opengameart.org/content/darkness-roadremake", cc0,
    "/raceaudio/s_darknessroad", date="2026-11-28", status="In-match music on the Windows build",
    credit="CC0. Source, license and SHA-256 retained in Credits/GameplayMusic.txt.",
    texture="Audio recording", poly="Not applicable", lod="Not applicable")
race_effects = json.loads((game / "assets/race-audio/sources.json").read_text(encoding="utf-8"))
for source in race_effects["sources"].values():
    add(source["title"], source["creator"], source["url"], race_effects["license"], date="2026-11-28",
        status="Race effects in /Game/DustCircuit/RaceAudio. Original samples: " + ", ".join(source["files"]),
        credit="CC0. Artist, source, license and adaptations recorded in Credits/RaceAudio.txt.",
        texture="Audio samples", poly="Not applicable", lod="Not applicable")
add("Industrial hardware, service yards and roadside aggregate", "Dust Circuit",
    "unreal/DustCircuit/Tools/DepotArt/industrial_detail.py", "Original mesh geometry", "/depot/detail/",
    date="2026-12-13", cost="Produced in-house", status="Native collision-free details in the eight competition districts",
    credit="Uses existing game materials. See Credits/Depot.txt and Credits/Environment.txt for source scans.")
add("Surface response and supply hardware", "Dust Circuit",
    "unreal/DustCircuit/Tools/Production/author_world_finish.py", "Original material graphs on existing licensed scans",
    "/m_supplyhardware|/m_field_ground_|/m_course_|/m_mountainsurface", date="2026-12-13", cost="Produced in-house",
    status="Route masks, terrain grain, wear and supply webbing",
    credit="Underlying terrain and wood credits retained in the Windows Credits folder.")
for title,script,keys in (
    ("Buggy body panels, running lights, cooling assembly and four damage states","author_vehicle_trim","rallytrim"),
    ("Six conifer models, seasonal needle atlas and four levels of detail","author_conifers","/verge/sm_pine|/verge/sm_snow|/verge/sm_highfir|/verge/sm_scots|/verge/sm_black|/verge/m_conifer|/verge/t_conifer"),
    ("Original exterior trim on the four credited mounted items","roof_shells","/armory/sm_"),
    ("Grasses, track markers and yard floodlights","verge_kit","/verge/sm_grass|/verge/sm_sedge|/verge/sm_straw|/verge/sm_passmarker|/verge/sm_floodlights|/verge/sm_racestand|/verge/sm_upland"),
    ("Aspen and thorn tree meshes with original leaf atlas","broadleaf_kit","/verge/sm_aspen|/verge/sm_acacia|/verge/m_broadleaf|/verge/t_broadleaf"),
    ("Green, dry, frost and heath grass and flowers","meadow_kit","/verge/sm_meadow|/verge/m_meadow|/verge/t_meadow"),
    ("Layered mountain terrain and regional stone and snow shading","skyline_kit","/verge/sm_watershed|/verge/sm_talusbelt|/verge/m_escarpment_"),
    ("Roadside markers and ground-fitted instance groups","author_landscape","/verge/sm_hazardgate"),
    ("Gravel and circuit wear masks generated from the road graphs","bake_rally_lines","/t_rallyline_"),
    ("Industrial catwalks, cabins and landmark trim","landmark_kit","sm_landmark_"),
    ("Roadside concrete, metal, column rock and apron shading","author_industrial_surfaces","m_castjersey|m_columnrock|m_maintenanceapron|m_field_weatheredpaint")):
    add(title, "Dust Circuit", "unreal/DustCircuit/Tools/Production/"+script+".py",
        "Original mesh geometry or material graphs over credited scans",keys,date="2026-12-13",
        cost="Produced in-house",status="Windows 0.18",credit="Underlying assets are credited in the Windows Credits folder.")
if (docs/"presentation-sources.csv").exists():rows.extend(table(docs/"presentation-sources.csv"))
out=docs/"ASSET_REGISTRY.csv"
with out.open("w",encoding="utf-8-sig",newline="") as file:
    writer=csv.DictWriter(file,fieldnames=columns);writer.writeheader();writer.writerows(rows)
print(f"Registered {len(rows)} source packs, scans and credited contributions")
