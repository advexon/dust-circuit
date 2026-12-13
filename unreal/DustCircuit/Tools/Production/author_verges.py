"""Fit the lighting, evergreen canopies, grass and roadside landmarks to actual drivable triangles."""
from collections import Counter
import json
from math import atan2, cos, degrees, hypot, pi, sin, tau
from pathlib import Path
from random import Random
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
from apron_ground import read_surfaces,surface_z
import verge_kit
from author_conifers import canopy_variant
import landmark_kit

LEVELS,ACTORS,LIB=kit.LEVELS,kit.ACTORS,kit.LIB
tag='CircuitScenery16'
keys='CinderBasin WhiteoutRelay TidebreakPort EmberCaldera Terrain001 Terrain002 OsmicRally SmallCircuit'.split()
layouts=json.loads((project/'Saved/DistrictExpansion/layouts.json').read_text())
art='/Game/DustCircuit/Districts/Art/'
# Colour temperature, sun elevation, direct light, diffuse sky, haze, optical limit, fog colour, exposure, saturation
grades=[
    (4940,23,7.7,1.16,.009,.40,(.49,.45,.39),-.32,1.015),
    (6330,26,5.4,1.02,.014,.59,(.54,.62,.71),-.19,.99),
    (5520,32,6.8,1.13,.009,.43,(.44,.52,.61),-.21,1.015),
    (4270,17,7.35,.98,.013,.45,(.52,.39,.32),-.29,1.04),
    (4960,24,7.,1.11,.006,.54,(.48,.54,.61),-.28,1.00),
    (5610,32,6.2,1.14,.008,.60,(.40,.49,.60),-.24,.985),
    (4890,23,7.4,1.07,.009,.42,(.58,.52,.43),-.27,1.025),
    (4580,19,7.5,1.01,.009,.43,(.58,.49,.41),-.26,1.01)]

def illuminate(scene,index):
    temp,angle,sun,fill,haze,limit,air,exp,sat=grades[index]
    found=Counter()
    for a in scene:
        if isinstance(a,u.DirectionalLight):
            found['key']+=1
            c=a.light_component
            c.modify()
            for k,v in dict(temperature=float(temp),intensity=sun,light_source_angle=1.45,
                            contact_shadow_length=.052,shadow_bias=.39,shadow_slope_bias=.46).items():
                c.set_editor_property(k,v)
            r=a.get_actor_rotation()
            r.pitch=-float(angle)
            a.set_actor_rotation(r,False)
        elif isinstance(a,u.SkyLight):
            found['sky']+=1
            c=a.light_component
            c.modify()
            c.set_editor_property('intensity',fill)
            c.set_light_color(u.LinearColor(.96,.974,1.,1.))
        elif isinstance(a,u.ExponentialHeightFog):
            found['mist']+=1
            c=a.get_component_by_class(u.ExponentialHeightFogComponent)
            c.modify()
            c.set_editor_property('fog_density',haze)
            c.set_editor_property('fog_max_opacity',limit)
            c.set_editor_property('fog_height_falloff',.017 if index in (4,5) else .054)
            c.set_editor_property('start_distance',4800.)
            c.set_editor_property('fog_inscattering_luminance',u.LinearColor(*air,1.))
        elif isinstance(a,u.PostProcessVolume) and a.actor_has_tag('DistrictAtmosphere'):
            found['grade']+=1
            a.modify()
            post=a.get_editor_property('settings')
            for k,v in dict(auto_exposure_bias=exp,color_saturation=u.Vector4(1.,1.,1.,sat),
                color_contrast=u.Vector4(1.,1.,1.,1.032),vignette_intensity=.245,
                bloom_intensity=.27,ambient_occlusion_intensity=1.14,ambient_occlusion_radius=104.).items():
                post.set_editor_property('override_'+k,True)
                post.set_editor_property(k,v)
            a.set_editor_property('settings',post)
    assert found['key']==found['sky']==found['grade']==1,found
    return dict(found)

def routes(i):
    if i<4:
        return kit.routes(i)
    d=layouts[keys[i]]
    pts=[(100*x,100*y) for x,y in d['nodes']]
    return [(pts[a],pts[b]) for a,b in d['edges']]

def dress(index,bank,landmarks):
    key=keys[index]
    assert LEVELS.load_level(kit.MAPS+key)
    for a in ACTORS.get_all_level_actors():
        if a.actor_has_tag(tag): ACTORS.destroy_actor(a)
    scene=ACTORS.get_all_level_actors()
    light=illuminate(scene,index)
    surfaces=read_surfaces(scene)
    assert surfaces
    rng=Random(460173+index)
    count=Counter()
    def prop(name,point,ang,scale,limit,shadow=True):
        if name in ('Pine','SnowFir'):
            name=canopy_variant(key,point.x,point.y)
        mesh=bank.get(name) or landmarks[name]
        kit.place(mesh,'Landscape | '+name,point,ang,scale,limit,shadow)
        count[name]+=1

    for a in scene:
        if not isinstance(a,u.StaticMeshActor):continue
        c=a.static_mesh_component
        if not c.static_mesh:continue
        kind=c.static_mesh.get_name()
        p=a.get_actor_location()
        rot=a.get_actor_rotation()
        scale=a.get_actor_scale3d()
        if kind in landmarks:
            prop(kind,p,rot,scale,62000 if kind not in ('SM_Forklift','SM_PipeWorks','SM_WeatherHut') else 29000)
        if kind=='SM_quiver_tree_01_NN' and index==6:
            c.modify()
            c.set_visibility(False)
            # Reuse the downloaded tree-line anchors and their collision.
            h=rng.uniform(.51,1.34)
            prop('Pine',p-u.Vector(0,0,30),rot,u.Vector(h,h,h),48400)
        elif kind=='SM_kerb' and index==6:
            c.modify()
            c.set_material(0,LIB.load_asset(art+'M_Course_terraintransition'))
        elif kind in ('SM_Barrier','SM_Basalt'):
            c.modify()
            c.set_material(0,LIB.load_asset(art+('M_CastJersey' if kind=='SM_Barrier' else 'M_ColumnRock')))
        elif kind in ('SM_Scrub','SM_Spruce'):
            # Keep collision shapes, visibility traces and AI geometry from the base level.
            c.modify()
            c.set_visibility(False)
            if kind=='SM_Spruce':
                prop('SnowFir',p,rot,u.Vector(scale.x*1.08,scale.y*1.08,scale.z*rng.uniform(.88,1.13)),125000)
            else:
                prop('Brush',p,rot,scale,26000)
        if kind=='SM_ServiceWorkshop' and index in (0,1,2,3,7):
            for sign in (-1,1):
                loc=p+a.get_actor_right_vector()*(408.*sign)+a.get_actor_forward_vector()*629.
                prop('Tower',loc,u.Rotator(yaw=rot.yaw+180+sign*27),u.Vector(.77,.77,.84),51000)
    spans=routes(index)
    def edge_distance(x,y):
        result=1e12
        for (ax,ay),(bx,by) in spans:
            dx,dy=bx-ax,by-ay
            f=max(0.,min(1.,((x-ax)*dx+(y-ay)*dy)/max(1.,dx*dx+dy*dy)))
            result=min(result,(ax+dx*f-x)**2+(ay+dy*f-y)**2)
        return result**.5

    def grounded(name,x,y,yaw,s,reach,sink=5,lean=False):
        z=surface_z(x,y,surfaces)
        if z is None:return
        pitch=roll=0.
        if lean:
            co,si=cos(yaw),sin(yaw)
            f=surface_z(x+co*135,y+si*135,surfaces)
            w=surface_z(x-si*105,y+co*105,surfaces)
            if None in (f,w):return
            pitch=degrees(atan2(f-z,135))
            roll=-degrees(atan2(w-z,105))
            if abs(pitch)>48 or abs(roll)>48:return
        prop(name,u.Vector(x,y,z-sink),u.Rotator(yaw=degrees(yaw),pitch=pitch,roll=roll),
             u.Vector(s,s,s),reach,name not in ('Sedge','Grass','Straw'))

    if index in (6,7):
        for angle,scale,h in ((61,1.10,.72),(117,1.53,1.43)):
            prop('Hills',u.Vector(),u.Rotator(yaw=angle+index*79),u.Vector(scale,scale,h),0,False)
    if index==7:
        # Elevated seating and lamp banks look back across the outside wall.
        for n,((ax,ay),(bx,by)) in enumerate(spans):
            dx,dy=bx-ax,by-ay
            yaw=atan2(dy,dx)
            if n%3!=1 and n not in (8,9,10,33,34,35):continue
            seat=n in (8,9,10,33,34,35)
            side=-3800 if seat else -2740
            x,y=(ax+bx)*.5-sin(yaw)*side,(ay+by)*.5+cos(yaw)*side
            if edge_distance(x,y)<2130:continue
            grounded('Stand' if seat else 'Tower',x,y,yaw+(pi if seat else pi*.5),
                     1.04 if seat else 1.12,63500,41)
    mountain=index in (4,5)
    palette=['Straw','Sedge','Sedge','Sedge','Straw','Grass','Grass','Grass'][index]
    for (ax,ay),(bx,by) in spans:
        dist=hypot(bx-ax,by-ay)
        if dist<60:continue
        dx,dy=(bx-ax)/dist,(by-ay)/dist
        yaw=atan2(dy,dx)
        # Untidy vegetation in staggered patches instead of a uniform line on either shoulder.
        steps=max(1,round(dist/(4350 if mountain else 1300 if index>=6 else 3170)))
        for n in range(steps):
            side=rng.choice((-1,1))
            along=(n+rng.uniform(.04,.97))*dist/steps
            offset=side*rng.uniform(725,1800) if mountain else side*rng.uniform(995,2400)
            if index==2:offset*=1.48
            xx=ax+dx*along-dy*offset
            yy=ay+dy*along+dx*offset
            if edge_distance(xx,yy)<(650 if mountain else 912):continue
            for k in range(1 if index==2 else 3):
                x,y=xx+dx*k*190+rng.uniform(-91,91),yy+dy*k*190+rng.uniform(-91,91)
                grounded(palette,x,y,yaw+rng.uniform(-.56,.56),rng.uniform(.62,1.34),13700,8,True)
            if index!=2 and rng.random()<.5:
                grounded('Brush' if index!=1 else 'LooseRock',xx,yy,yaw,rng.uniform(.48,1.02),21700,10,True)
        if mountain:
            for n in range(round(dist/4680)):
                t=(n+.52)*4680
                for side in (-1,1):
                    x,y=ax+dx*t-dy*667*side,ay+dy*t+dx*667*side
                    if edge_distance(x,y)>603:grounded('Post',x,y,yaw,1.12,26300)
    # Group high trees behind the road valley. Leave all the start grid and junction approaches clear.
    if mountain or index==7:
        radius=182000 if mountain else 25800
        for k in range(64 if mountain else 30):
            a=(k+rng.random())*tau/(64 if mountain else 30)
            r=rng.uniform(.83,1.15)*radius if mountain else rng.uniform(.87,1.05)*radius
            xx,yy=cos(a)*r,sin(a)*r
            for j in range(rng.randrange(5,17)):
                x=xx+rng.gauss(0,2350 if mountain else 1150)
                y=yy+rng.gauss(0,2100 if mountain else 1050)
                if edge_distance(x,y)>(8200 if mountain else 2800):
                    grounded('Pine',x,y,rng.random()*tau,rng.uniform(.64,1.67),112000,53)
    if mountain:
        # The outer belt disappears behind the first ridge in the chase view.
        # Stagger smaller stands across the slopes. Keep sight lines through
        # junctions, the driveable shoulders and the supply sites clear.
        stands=[]
        def clear(x,y):
            return edge_distance(x,y)>2450 and all(
                (x-px*100)**2+(y-py*100)**2>5300**2 for px,py in layouts[key]['nodes'])
        for (ax,ay),(bx,by) in spans:
            dist=hypot(bx-ax,by-ay)
            if dist<12000:continue
            dx,dy=(bx-ax)/dist,(by-ay)/dist
            pieces=max(1,round(dist/11900))
            side=rng.choice((-1,1))
            for n in range(pieces):
                along=(n+rng.uniform(.28,.72))*dist/pieces
                if rng.random()<.79:side=-side
                off=side*rng.uniform(3700,9100)
                xx,yy=ax+dx*along-dy*off,ay+dy*along+dx*off
                if not clear(xx,yy):continue
                height=rng.uniform(.79,1.41)
                cluster=[]
                for j in range(rng.randrange(10,26)):
                    x,y=xx+rng.gauss(0,1320),yy+rng.gauss(0,1330)
                    if not clear(x,y) or any((x-u0)**2+(y-v0)**2<340**2 for u0,v0 in cluster):continue
                    cluster.append((x,y))
                    grounded('Pine',x,y,rng.random()*tau,rng.uniform(.48,1.27)*height,53800,55)
                if cluster:stands.append(cluster)
                # Low scree and shrubs pick up the edge of the same copse.
                for j in range(5):
                    x,y=xx-dy*(-off*.58)+rng.gauss(0,540),yy+dx*(-off*.58)+rng.gauss(0,540)
                    if edge_distance(x,y)<1020:continue
                    grounded('LooseRock' if j%3==0 else 'Brush',x,y,rng.random()*tau,rng.uniform(.62,1.31),22700,12,True)
        assert len(stands)>58,key
    assert LEVELS.save_current_level()
    u.log('DISTRICT_FINAL '+key+' '+str(count))
    return {'light':light,'placed':dict(count)}

def main():
    bank=verge_kit.bake()
    bank.update(Brush=LIB.load_asset(art+'SM_Field_Brush'),LooseRock=LIB.load_asset(art+'SM_Field_Scree'))
    kit.TAG=tag
    landmarks=landmark_kit.bake()
    result={}
    for index,key in enumerate(keys):
        result[key]=dress(index,bank,landmarks)
    for key,v in result.items():
        assert LEVELS.load_level(kit.MAPS+key)
        pieces=[a.static_mesh_component for a in ACTORS.get_all_level_actors() if a.actor_has_tag(tag)]
        assert len(pieces)==sum(v['placed'].values()) and len(pieces)>35,key
        assert all(c.static_mesh and c.get_editor_property("body_instance").get_editor_property("collision_enabled")
            ==u.CollisionEnabled.NO_COLLISION for c in pieces),key
    (project/'Saved/PC016-verges.json').write_text(json.dumps(result,indent=2))
    u.log('SCENERY_VERIFIED '+str(sum(sum(v['placed'].values()) for v in result.values())))

main()
