"""Ground-fit the eight battlefields with fixed-seed, collision-free landscape layers."""
from collections import Counter, defaultdict
import json,sys
from pathlib import Path
from random import Random
from math import sin,cos,tau,hypot,atan,degrees,pi,floor,atan2
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
from apron_ground import read_surfaces
from author_world_finish import art, asset, lib
from bake_habitat import instancing
import skyline_kit, meadow_kit, broadleaf_kit
from verge_kit import bake_mesh

root=art+'Verge/'
tag='CircuitLand18'
keys='CinderBasin WhiteoutRelay TidebreakPort EmberCaldera Terrain001 Terrain002 OsmicRally SmallCircuit'.split()
layouts=json.loads((project/'Saved/DistrictExpansion/layouts.json').read_text())
trees=['Pine','HighFir','ScotsPine','BlackSpruce','SnowFir','SnowSpruce','Aspen','Acacia']
stones=['GraniteOutcrop','Scree','Sandstone']
herbs=list(meadow_kit.habitats)

def warning_board():
    # A double-sided gravel rally gate. Alternate the yellow and black bars
    # on both faces. Breakaway posts have narrow, sunk galvanized legs.
    b=kit.Batch()
    for y in (-46,46):
        b.box((0,y,48),(7,7,154),kit.ZINC)
        b.box((0,y,39),(8,8,18),kit.INK)
    b.box((0,0,114),(9,139,63),kit.INK)
    for d in (-1,1):
        for side in (-1,1):
            for offset in (-1,1):
                x=d*5.
                pts=[(x,side*(k+offset*30),z) for k,z in ((-4,87),(12,87),(30,141),(14,141))]
                if side*d<0:pts.reverse()
                b.quad(*pts,kit.SAFETY)
        b.box((d*5,0,140),(1,131,3),kit.IVORY)
    return bake_mesh(b,'HazardGate',kit.PAINT)

def build():
    book={n:asset(root+'SM_Meadow'+n) for n in herbs}
    book.update({n:asset(root+'SM_'+n) for n in trees[:6]})
    book.update({n:asset(art+'SM_Field_'+n) for n in ('Scree','GraniteOutcrop','Brush','Snag')})
    book['Sandstone']=asset('/Game/DustCircuit/Art/SM_Sandstone')
    book['Marker']=asset(root+'SM_PassMarker')
    if u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(),'ReusePlanting'):
        book['Gate']=asset(root+'SM_HazardGate')
        book.update({n:asset(root+'SM_'+n) for n in trees[6:]})
    else:
        book['Gate']=warning_board()
        book.update(broadleaf_kit.bake())
    instancing(book.values())
    return book

class Surface:
    def __init__(self,scene,index):
        # The safety plane under a downloaded track is not a planting bed.
        road={'SM_kerb','SM_track','SM_Road','Cube','SM_terraintransition'}
        ground=[a for a in scene if isinstance(a,u.StaticMeshActor) and a.actor_has_tag('DistrictGround')
                and a.static_mesh_component.static_mesh.get_name() not in road]
        surfaces=read_surfaces(ground)
        assert len(surfaces)==1,(index,len(surfaces))
        self.mesh,self.tree,self.tr,(middle,extent)=surfaces[0]
        self.top=middle.z+extent.z+1000
        self.opts=u.GeometryScriptSpatialQueryOptions()
        self.down=u.Vector(0,0,-1)
        self.normals={}
        self.zfactor=abs(ground[0].get_actor_scale3d().z/ground[0].get_actor_scale3d().x)

    def at(self,x,y):
        start=self.tr.inverse_transform_location(u.Vector(x,y,self.top))
        _,h,_=self.mesh.find_nearest_ray_intersection_with_mesh(self.tree,start,self.down,self.opts)
        if not h.hit:return None
        face=h.hit_triangle_id
        grad=self.normals.get(face)
        if grad is None:
            n=self.mesh.get_triangle_face_normal(face)
            if isinstance(n,tuple):n=next(v for v in n if isinstance(v,u.Vector))
            factor=-self.zfactor/n.z if abs(n.z)>.01 else 1000.
            grad=self.normals[face]=(factor*n.x,factor*n.y)
        return (self.tr.transform_location(h.hit_position).z,*grad)

class Roads:
    def __init__(self,i,key,scene):
        if i<4:self.spans=kit.routes(i)
        else:
            d=layouts[key]
            p=[(100*x,100*y) for x,y in d['nodes']]
            self.spans=[(p[a],p[b]) for a,b in d['edges']]
        self.grid=defaultdict(list)
        for (ax,ay),(bx,by) in self.spans:
            dx,dy=bx-ax,by-ay
            v=(ax,ay,dx,dy,1./max(1.,dx*dx+dy*dy))
            for cx in range(floor(min(ax,bx)/7000)-1,floor(max(ax,bx)/7000)+2):
                for cy in range(floor(min(ay,by)/7000)-1,floor(max(ay,by)/7000)+2):
                    self.grid[cx,cy].append(v)
        self.avoid=defaultdict(list)
        def clear(p,r):
            for cx in range(floor((p.x-r)/5000),floor((p.x+r)/5000)+1):
                for cy in range(floor((p.y-r)/5000),floor((p.y+r)/5000)+1):
                    self.avoid[cx,cy].append((p.x,p.y,r))
        for a in scene:
            if isinstance(a,u.PlayerStart) or a.actor_has_tag('DistrictGrid'):
                clear(a.get_actor_location(),1970)
            elif a.actor_has_tag('DistrictSite'):
                clear(a.get_actor_location(),2550 if i<4 else 1190)
            elif isinstance(a,u.StaticMeshActor) and a.static_mesh_component.static_mesh:
                label=a.static_mesh_component.static_mesh.get_name()
                if label.startswith('SM_ServiceWorkshop') or 'Apron' in label or label in ('SM_Gantry','SM_Headframe','SM_WeatherHut','SM_CoolingStack','SM_Dish','SM_Vessel'):
                    m,e=a.get_actor_bounds(False)
                    clear(m,min(2350,max(e.x,e.y)+460))

    def distance(self,x,y):
        best=1e9
        for ax,ay,dx,dy,k in self.grid.get((floor(x/7000),floor(y/7000)),()):
            px=x-ax
            py=y-ay
            f=min(1.,max(0.,(px*dx+py*dy)*k))
            best=min(best,(px-f*dx)**2+(py-f*dy)**2)
        return best**.5

    def free(self,x,y,space):
        for ax,ay,r in self.avoid.get((floor(x/5000),floor(y/5000)),()):
            if (x-ax)**2+(y-ay)**2<(r+space)**2:return False
        return True


class District:
    def __init__(self,i,key,scene,book):
        self.i=i
        self.key=key
        self.book=book
        self.soil=Surface(scene,i)
        self.road=Roads(i,key,scene)
        self.r=Random(85321+377*i)
        self.instances=defaultdict(list)
        self.track=(835,835,1275,835,550,550,895,1420)[i]
        self.radius=(99500,99500,99500,99500,194000,194000,39400,36700)[i]
        self.tree_mix=(('Acacia',)*5,('SnowSpruce','SnowFir','SnowFir'),
                       ('Aspen','ScotsPine','Aspen'),('Acacia','BlackSpruce'),
                       ('ScotsPine','Pine','BlackSpruce','Aspen','HighFir'),
                       ('HighFir','Aspen','Pine','BlackSpruce','Aspen'),
                       ('Aspen','Aspen','HighFir','ScotsPine','Pine','Aspen'),
                       ('ScotsPine','Aspen','Aspen','Aspen','Pine'))[i]
        self.tufts=(('Dry',)*3,('Frost',),('Dry','Heath'),('Dry','Dry','Heath'),
                    ('Heath','Dry','Dry','Green'),('Green','Heath','Heath'),
                    ('Green',)*4+('Heath',),('Green','Green','Heath'))[i]
        self.wood=defaultdict(list)
        self.closest=defaultdict(lambda:1e9)
        self.bounds={k:m.get_bounding_box() for k,m in book.items()}

    def add(self,name,x,y,size,yaw=None,depth=1.,width=1.,sink=0):
        if max(abs(x),abs(y))>self.radius:return False
        tree=name in trees
        stone=name in stones
        grass=name in herbs
        peg=name in ('Marker','Gate')
        limit=self.track
        if tree:limit+=850+size*255
        elif stone:limit+=max(120,size*42)
        elif grass:limit+=128*size
        elif not peg:limit+=285
        distance=self.road.distance(x,y)
        if distance<limit:return False
        if not self.road.free(x,y,550 if tree or (stone and size>2) else -650 if grass else 0):return False
        if tree:
            xx,yy=floor(x/600),floor(y/600)
            for x0 in range(xx-1,xx+2):
                for y0 in range(yy-1,yy+2):
                    if any((x-ax)**2+(y-ay)**2<(168*(s+size))**2 for ax,ay,s in self.wood.get((x0,y0),())):return False
        point=self.soil.at(x,y)
        if point is None:return False
        z,sx,sy=point
        slope=hypot(sx,sy)
        if slope>(1.36 if stone else .79 if tree else .60):return False
        if tree:self.wood[xx,yy].append((x,y,size))
        if yaw is None:yaw=self.r.random()*tau
        pitch=roll=0.
        if not (peg or tree):
            pitch=degrees(atan(sx*cos(yaw)+sy*sin(yaw)))
            roll=-degrees(atan((-sx*sin(yaw)+sy*cos(yaw))*cos(pitch*pi/180)))
        if tree:
            pitch=self.r.uniform(-4.,4.)
            roll=self.r.uniform(-3.,3.)
        b=self.bounds[name]
        if stone or name in ('Brush','Snag'):
            # Stone sizes are in metres. Bury the base of scanned rocks,
            # with extra depth for sloped banks, irrespective of mesh pivot.
            size*=100./(b.max.x-b.min.x if name=='Snag' else max(b.max.x-b.min.x,b.max.y-b.min.y))
            sink+=size*depth*(b.min.z+(.21 if stone else .12)*(b.max.z-b.min.z))
        z-=sink
        rot=u.Rotator(yaw=degrees(yaw),pitch=pitch,roll=roll)
        tf=u.Transform(location=[x,y,z],rotation=rot,scale=[size,width*size,depth*size])
        self.instances[name].append(tf)
        group='trees' if tree else 'stone' if stone else 'grass' if grass else 'furniture' if peg else 'brush'
        self.closest[group]=min(self.closest[group],distance)
        return True

    def meadow(self,x,y,reach,n):
        r=self.r
        kind=r.choice(self.tufts)
        hue=r.uniform(.57,1.03)
        for _ in range(n):
            xx=x+r.gauss(0,reach)
            yy=y+r.gauss(0,reach*.78)
            c=kind if r.random()<.83 else r.choice(self.tufts)
            self.add(c,xx,yy,r.uniform(.83,1.42),depth=hue*r.uniform(.73,1.27),sink=2)

    def hillside(self,x,y,dense):
        r=self.r
        scale=r.uniform(.89,1.40)
        height=r.uniform(.78,1.22)
        main=r.choice(self.tree_mix)
        for _ in range(dense):
            xx,yy=x+r.gauss(0,1430),y+r.gauss(0,1180)
            size=r.uniform(.44,1.38)*scale
            kind=main if r.random()<.56 else r.choice(self.tree_mix)
            if self.add(kind,xx,yy,size,depth=height*r.uniform(.85,1.19),width=r.uniform(.87,1.12),sink=18):
                if r.random()<.29:
                    self.add('Brush',xx+r.uniform(-530,530),yy+r.uniform(-530,530),r.uniform(.86,2.26),depth=.68)
        if dense>7 and r.random()<.44:
            self.add('Snag',x,y,r.uniform(3.4,6.5),depth=1.4,width=1.35)
        self.meadow(x,y,915,min(dense,9))

    def ridge(self,x,y,size):
        r=self.r
        length=r.uniform(.49,1.44)*size
        base=r.choice(('Sandstone','Sandstone','GraniteOutcrop')) if self.i==0 else 'GraniteOutcrop'
        yaw=r.random()*tau
        for n in range(r.randint(3,7)):
            j=1. if not n else r.uniform(.27,.78)
            step=0 if not n else r.uniform(-1.05,1.05)*length*100
            cross=r.gauss(0,size*21)
            xx=x+step*cos(yaw)-cross*sin(yaw)
            yy=y+step*sin(yaw)+cross*cos(yaw)
            self.add(base,xx,yy,j*size,yaw+r.uniform(-.65,.65),
                     r.uniform(.72,1.45) if self.i in (0,3,4) else r.uniform(.55,1.2),r.uniform(.63,1.2))
        for n in range(5):
            self.add('Scree',x+r.gauss(0,70*size),y+r.gauss(0,63*size),r.uniform(.43,2.63),depth=r.uniform(.81,1.32))
        if self.i!=1 and r.random()<.68:
            self.add('Brush',x+size*62,y,r.uniform(.87,1.84),depth=.65)


    def scatter(self):
        r=self.r
        i=self.i
        small=i>=6
        mountain=i in (4,5)
        # Stagger banks on opposite sides of the racing line. Vary their
        # width and depth over long stretches so a crest reveals new shapes.
        density=(.40,.32,.15,.32,.65,.81,.95,.81)[i]
        for lane,((ax,ay),(bx,by)) in enumerate(self.road.spans):
            length=hypot(bx-ax,by-ay)
            if length<10:continue
            dx,dy=(bx-ax)/length,(by-ay)/length
            yaw=atan2(dy,dx)
            for sign in [-1,1]:
                t=r.uniform(30,240)
                phase=r.random()*tau
                while t<length:
                    x,y=ax+dx*t,ay+dy*t
                    wet=sin(phase+t*.0012)+.39*cos(t*.0021)
                    if r.random()<density*(1.+wet*.34):
                        off=sign*(self.track+r.uniform(207,601))
                        px,py=x-dy*off,y+dx*off
                        self.add(r.choice(self.tufts),px,py,r.uniform(.85,1.28),depth=r.uniform(.43,.81),sink=3)
                        if r.random()<density*.81:
                            off+=sign*r.uniform(235,693)
                            self.meadow(x-dy*off,y+dx*off,275,3)
                    if r.random()<( .19 if not small else .42):
                        off=sign*(self.track+r.uniform(196,910))
                        name='Scree' if r.random()<.58 or i==1 else 'Brush'
                        self.add(name,x-dy*off,y+dx*off,r.uniform(.47,1.59),depth=.72)
                    t+=r.uniform(207,393)
                # Banked cuts and shelter belts. Leave windows for long sight lines.
                for n in range(max(1,round(length/(7550 if not small else 3270)))):
                    t=length*(n+r.uniform(.09,.91))/max(1,round(length/(7550 if not small else 3270)))
                    off=sign*(self.track+r.uniform(1650,6170 if not small else 3130))
                    x,y=ax+dx*t-dy*off,ay+dy*t+dx*off
                    if r.random()<(.27,.66,.22,.21,.58,.72,.86,.73)[i]:
                        self.hillside(x,y,r.randint(4,14) if i not in (0,2,3) else r.randint(2,5))
                    if r.random()<(.82,.58,.22,.80,.73,.62,.61,.35)[i]:
                        self.ridge(x,y,r.uniform(3.2,11.7) if not small else r.uniform(2.5,6.3))
                    if r.random()<density*1.3:
                        self.meadow(x,y,915,12)
                if not mountain and i!=2:
                    for n in range(max(1,round(length/4700))):
                        t=min(length*.76,1650+4700*n)
                        off=sign*(self.track+107)
                        if not small or lane%2==0:
                            self.add('Marker',ax+t*dx-off*dy,ay+t*dy+off*dx,1.06,yaw)
                    if (lane%3==0 if small else lane%2==0) and sign==(1 if lane%2 else -1):
                        t=length*.61
                        off=sign*(self.track+203)
                        self.add('Gate',ax+t*dx-off*dy,ay+t*dy+off*dx,1.09,yaw)
        # Cluster the interior around rocky spines, open meadows and groves.
        # The road passes are deterministic regardless of the order of actors.
        clusters=(396,493,179,409,703,827,169,123)[i]
        for n in range(clusters):
            x,y=r.uniform(-self.radius,self.radius),r.uniform(-self.radius,self.radius)
            if self.road.distance(x,y)<self.track+1150:continue
            seam=sin(.00019*x+.7*sin(.00014*y))+.7*cos(.00017*y-.00008*x)
            if r.random()<(.66,.48,.52,.79,.66,.59,.49,.35)[i]:
                extent=r.uniform(3.8,10.7 if small else 19.7)
                self.ridge(x,y,extent)
            if r.random()<(.34,.91,.53,.31,.77,.93,.94,.84)[i]+.18*seam:
                count=r.randint(8,24) if i not in (0,2,3) else r.randint(2,6)
                self.hillside(x,y,count)
            if r.random()<density:
                self.meadow(x,y,870,15)
        if small:
            # The wooded circuit infield is seen almost edge-on from the car.
            # Anchor the tall trunks with a continuous taper of fine grass.
            for n in range(10500 if i==6 else 4900):
                x,y=r.uniform(-31000,31000),r.uniform(-31000,31000)
                if self.road.distance(x,y)>self.track+200:
                    self.add(r.choice(self.tufts),x,y,r.uniform(.9,1.59),depth=r.uniform(.52,1.2))
        else:
            for n in range(870 if mountain else 430):
                if r.random()<density*1.23:
                    self.meadow(r.uniform(-self.radius,self.radius),r.uniform(-self.radius,self.radius),883,r.randint(5,14))

    def install(self):
        counts={}
        for name,poses in self.instances.items():
            a=kit.ACTORS.spawn_actor_from_class(u.CircuitPlanting,u.Vector(),u.Rotator())
            a.set_actor_label('Habitat | '+name)
            a.tags=[tag,name]
            c=a.get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
            c.modify()
            c.set_static_mesh(self.book[name])
            reach=14500 if name in herbs else 23300 if name in ('Scree','Brush','Snag','Marker') else 35900 if name=='Gate' else 83000
            c.set_cull_distances(int(.81*reach),reach)
            c.set_cast_shadow(name in trees or name in ('GraniteOutcrop','Sandstone','Gate'))
            c.add_instances(poses,False,False,False)
            assert c.get_instance_count()==len(poses)
            counts[name]=len(poses)
        return dict(sorted(counts.items()))

def main():
    book=build()
    horizon=([asset(root+'SM_TalusBelt'),asset(root+'SM_Watershed')],
             {k:asset(root+'M_Escarpment_'+k) for k in skyline_kit.PALETTES})
    report={}
    for key in ['OsmicRally','SmallCircuit']+keys[:6]:
        i=keys.index(key)
        assert kit.LEVELS.load_level(kit.MAPS+key)
        for a in kit.ACTORS.get_all_level_actors():
            if a.actor_has_tag(tag):kit.ACTORS.destroy_actor(a)
        scene=kit.ACTORS.get_all_level_actors()
        bed=District(i,key,scene,book)
        bed.scatter()
        counts=bed.install()
        if i==6:
            # Reduce the severe self-shadow of the densest spruce stands.
            for a in scene:
                if isinstance(a,u.SkyLight):
                    a.light_component.modify()
                    a.light_component.set_editor_property('intensity',1.27)
        ridges=skyline_kit.place(key,scene,horizon)
        assert kit.LEVELS.save_current_level()
        groups={k:sum(counts.get(t,0) for t in v) for k,v in dict(
            trees=trees,rock=stones,grass=herbs,brush=['Brush','Snag'],markers=['Marker','Gate']).items()}
        report[key]=dict(instances=counts,totals=groups,minimumRoadDistanceCm={n:round(x) for n,x in bed.closest.items()},
                        ridges=ridges,components=len(counts))
        u.log('LAND_SAVED '+key+' '+str(groups))
        del bed,scene
    for key,data in report.items():
        assert kit.LEVELS.load_level(kit.MAPS+key)
        numbers=Counter()
        ridges=Counter()
        for a in kit.ACTORS.get_all_level_actors():
            if not a.actor_has_tag(tag):continue
            if isinstance(a,u.CircuitPlanting):
                c=a.get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
                numbers[str(a.tags[1])]+=c.get_instance_count()
                assert c.get_editor_property('instance_end_cull_distance')>0
            else:
                c=a.static_mesh_component
                ridges[c.static_mesh.get_name()]+=1
            assert c.static_mesh and c.get_editor_property('body_instance').get_editor_property('collision_enabled')==u.CollisionEnabled.NO_COLLISION
        assert numbers==data['instances'] and ridges==data['ridges'],(key,numbers,ridges)
        assert min(data['totals'][k] for k in ('trees','rock','grass'))>30,key
    (project/'Saved/PC018-landscape.json').write_text(json.dumps(report,indent=2))
    u.log('LANDSCAPE_VERIFIED '+str(sum(sum(d['instances'].values()) for d in report.values())))

if __name__=='__main__':
    main()
