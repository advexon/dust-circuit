"""Set district sunlight, aerial perspective and roadside vegetation. Run after installing depots."""
import json
import math
from pathlib import Path
import random
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0,str(project/"Tools/DepotArt"))
from apron_ground import read_surfaces,surface_z

levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
lib=u.EditorAssetLibrary
layouts=json.loads((project/"Saved/DistrictExpansion/layouts.json").read_text())
root="/Game/DustCircuit/Districts/"
tag="DistrictAtmosphere"
# temperature, sun altitude, key/fill intensities, fill colour, fog density, fog limit, exposure compensation, saturation
looks={
    "CinderBasin":(4420,25,6.3,.81,(.94,.945,1),.006,.28,-.25,1.08),
    "WhiteoutRelay":(6080,28,4.6,.87,(.85,.93,1),.008,.36,-.14,1.025),
    "TidebreakPort":(5230,34,6.,.76,(.83,.92,1),.005,.23,-.21,1.09),
    "EmberCaldera":(3760,21,6.5,.65,(.94,.86,1),.008,.31,-.36,1.105),
    "Terrain001":(4730,30,5.75,.77,(.89,.94,1),.004,.225,-.28,1.09),
    "Terrain002":(5260,31,5.4,.75,(.79,.905,1),.0065,.305,-.30,1.08),
    "OsmicRally":(4500,26,5.65,.77,(.95,.95,1),.006,.28,-.22,1.13),
    "SmallCircuit":(4070,23,5.8,.73,(.92,.92,1),.005,.23,-.22,1.075)
}

def environment(key,items):
    temp,angle,sun,fill,tint,density,limit,exposure,sat=looks[key]
    for a in items:
        if isinstance(a,u.DirectionalLight):
            c=a.light_component
            c.modify()
            c.set_editor_property("use_temperature",True)
            c.set_editor_property("temperature",float(temp))
            c.set_editor_property("intensity",sun)
            c.set_editor_property("light_source_angle",1.18)
            c.set_editor_property("contact_shadow_length",.025)
            r=a.get_actor_rotation()
            r.pitch=-float(angle)
            a.set_actor_rotation(r,False)
        elif isinstance(a,u.SkyLight):
            c=a.light_component
            c.modify()
            c.set_editor_property("intensity",fill)
            c.set_light_color(u.LinearColor(*tint,1))
        elif isinstance(a,u.ExponentialHeightFog):
            c=a.get_component_by_class(u.ExponentialHeightFogComponent)
            c.modify()
            c.set_editor_property("fog_density",density)
            c.set_editor_property("fog_max_opacity",limit)
            c.set_editor_property("start_distance",7200.)
            c.set_editor_property("fog_height_falloff",.085)
    grade=actors.spawn_actor_from_class(u.PostProcessVolume,u.Vector(0,0,0),u.Rotator())
    grade.tags=[tag]
    grade.set_actor_label("Film response | "+key)
    grade.set_editor_property("unbound",True)
    settings=grade.get_editor_property("settings")
    for k,value in {
        "auto_exposure_bias":exposure,
        "color_saturation":u.Vector4(1,1,1,sat),
        "color_contrast":u.Vector4(1,1,1,1.045),
        "vignette_intensity":.22,
        "bloom_intensity":.21,
        "ambient_occlusion_intensity":.76,
        "ambient_occlusion_radius":125.
    }.items():
        settings.set_editor_property("override_"+k,True)
        settings.set_editor_property(k,value)
    grade.set_editor_property("settings",settings)


def prop(mesh,label,x,y,z,yaw,scale,cull):
    a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(x,y,z),u.Rotator(yaw=yaw))
    a.tags=[tag]
    a.set_actor_label(label)
    c=a.static_mesh_component
    c.set_static_mesh(mesh)
    a.set_actor_scale3d(u.Vector(*scale))
    c.set_collision_profile_name("NoCollision")
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(False)
    if cull:
        c.set_editor_property("ld_max_draw_distance",float(cull))
    return a


def roadside(key,items):
    # Distant mountains sit beyond the playable perimeter. The infield remains drivable.
    if key in ("OsmicRally","SmallCircuit"):
        ridge="cinder" if key=="OsmicRally" else "caldera"
        mesh=lib.load_asset(root+"Art/SM_Relief_"+ridge)
        scale=.49 if key=="OsmicRally" else .39
        prop(mesh,"Distant ridge",0,0,-160,0,(scale,scale,.52),0)
    if key not in layouts:
        return 0
    rng=random.Random(5219+list(looks).index(key))
    d=layouts[key]
    surfaces=read_surfaces(items)
    assert surfaces
    mountain=key.startswith("Terrain")
    brush=lib.load_asset("/Game/Namaqualand/Meshes/Foliage/NN/SM_wild_rooibos_bush_a_NN")
    scree=lib.load_asset(root+"Art/SM_Field_Scree")
    assert brush and scree
    count=0
    segments=[(d["nodes"][a],d["nodes"][b]) for a,b in d["edges"]]
    def near_road(x,y):
        for (ax,ay),(bx,by) in segments:
            dx=bx-ax
            dy=by-ay
            t=min(1,max(0,((x-ax)*dx+(y-ay)*dy)/max(.001,dx*dx+dy*dy)))
            if (ax+dx*t-x)**2+(ay+dy*t-y)**2<9**2:
                return True
        return False
    for (ax,ay),(bx,by) in segments:
        length=math.hypot(bx-ax,by-ay)
        if length<1: continue
        ux,uy=(bx-ax)/length,(by-ay)/length
        for group in range(max(1,int(length/88.)) if mountain else 2):
            t=rng.uniform(.02,.98)
            side=rng.choice([-1,1])*rng.uniform(12,53 if mountain else 31)
            xx=ax+(bx-ax)*t-side*uy
            yy=ay+(by-ay)*t+side*ux
            for _ in range(rng.randint(3,6)):
                x,y=xx+rng.gauss(0,3.4),yy+rng.gauss(0,3.4)
                if near_road(x,y) or any(math.hypot(x*100-sx,y*100-sy)<1350 for _,sx,sy in d["sites"]):continue
                z=surface_z(x*100,y*100,surfaces)
                if z is None or (not mountain and z<-800):continue
                rock=rng.random()<(.33 if mountain else .15)
                mesh=scree if rock else brush
                b=mesh.get_bounding_box()
                size=rng.uniform(38,129) if rock else rng.uniform(26,79)
                s=size/max(b.max.x-b.min.x,b.max.y-b.min.y,1.)
                prop(mesh,"Shale" if rock else "Wild scrub",100*x,100*y,z-b.min.z*s-size*.075,
                     rng.uniform(-180,180),(s,s,s),14800 if rock else 21500)
                count+=1
    assert count>120,(key,count)
    return count


report={}
for key in looks:
    assert levels.load_level(root+"Royale/"+key)
    for a in actors.get_all_level_actors():
        if a.actor_has_tag(tag):
            actors.destroy_actor(a)
    items=actors.get_all_level_actors()
    environment(key,items)
    report[key]=roadside(key,items)
    assert levels.save_current_level()
    u.log("LIGHTING_SAVED "+key+" "+str(report[key]))
for key,n in report.items():
    assert levels.load_level(root+"Royale/"+key)
    layer=[a for a in actors.get_all_level_actors() if a.actor_has_tag(tag)]
    assert sum(isinstance(a,u.PostProcessVolume) for a in layer)==1
    meshes=[a.static_mesh_component for a in layer if isinstance(a,u.StaticMeshActor)]
    assert len(meshes)==n+int(key in ("OsmicRally","SmallCircuit"))
    assert all(c.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION for c in meshes)
(project/"Saved/PC015-vegetation.json").write_text(json.dumps(report,indent=2))
u.log("LIGHTING_VERIFIED "+str(report))
