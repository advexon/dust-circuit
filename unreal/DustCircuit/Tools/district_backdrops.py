"""Fit a patch of the Fab showcase and public elevation maps to the districts."""
import json
import math
import struct
import unreal as u

def place_showcase(key,data,ground,project,place):
    if key not in ('cinder','caldera'):return 0
    for path in u.EditorAssetLibrary.list_assets('/Game/Namaqualand/Textures'):
        tex=u.EditorAssetLibrary.load_asset(path)
        if isinstance(tex,u.Texture2D) and tex.get_editor_property('max_texture_size')!=2048:
            tex.set_editor_property('max_texture_size',2048);u.EditorAssetLibrary.save_loaded_asset(tex,False)
    groups=json.loads((project/'Tools/FabArt/ShowcasePatch.json').read_text())
    load=u.EditorAssetLibrary.load_asset
    routes=data['routes']
    stops=data['depots']
    bulky=[p for p in data['props'] if p['type'] in ('Tank','Workshop','Outcrop','Container','Headframe','CoolingStack')]
    def clearance(x,y):
        for (a,b),(c,d) in routes:
            dx,dy=c-a,d-b;t=max(0,min(1,((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy)))
            if math.hypot(x-a-t*dx,y-b-t*dy)<17:return False
        return all(math.hypot(x-a,y-b)>9 for a,b in stops) and all(math.hypot(x-p['x'],y-p['z'])>10 for p in bulky)
    patches=[(0,11,62,12),(2,-15,87,104),(6,79,-72,211)] if key=='cinder' else [(4,-95,50,32)]
    total=0
    for index,du,dv,yaw in patches:
        _,sx,sy=data['sites'][index]
        angle=math.radians(yaw);c,s=math.cos(angle),math.sin(angle)
        for path,rows in groups.items():
            stone='/General/' in path
            if key=='caldera' and not stone:continue
            mesh=load(path);assert mesh,path
            for row in rows:
                xx,yy,_,roll,pitch,turn,kx,ky,kz=row
                x=sx+du+c*xx/100-s*(yy/100-14);y=sy+dv+s*xx/100+c*(yy/100-14)
                if not clearance(x,y):continue
                z=ground(x,y)-(35 if 'cliff_side' in path else 4)
                a=place(mesh,'Namaqualand '+mesh.get_name(),x*100,y*100,z,(kx,ky,kz))
                a.set_actor_rotation(u.Rotator(roll=roll,pitch=pitch,yaw=turn+yaw),False)
                a.tags=['FieldDressing','DistrictProp','FabShowcase']
                comp=a.static_mesh_component
                comp.set_editor_property('ld_max_draw_distance',float(65000 if stone else 22000))
                if not stone:comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
                total+=1
    return total

def place_relief(key,project,mesh,place,material):
    if key=='port':return
    # Public USGS elevation samples run north to south. Feather only the distant skirt.
    data=(project.parents[1]/'assets/rally'/(key+'-relief.dem')).read_bytes()
    samples=struct.unpack('<'+'H'*(len(data)//2),data)
    n=math.isqrt(len(samples));assert n*n==len(samples)
    datum,gain={'cinder':(1395,.16),'relay':(1370,.115),'caldera':(945,.145)}[key]
    vertices=[];uv=[];tris=[]
    for j in range(n):
        for i in range(n):
            x=(i/(n-1)-.5)*3700;y=(j/(n-1)-.5)*3700
            # Entire 2 km square stays driveable, including the corners.
            rim=max(0,min(1,(max(abs(x),abs(y))-1005)/260))
            h=-33+rim*rim*(3-2*rim)*max(1,(samples[j*n+i]-datum)*gain)
            vertices.append((x*100,y*100,h*100));uv.append((x/32,y/32))
            if i and j and max(abs(x),abs(y))>1000:
                k=j*n+i;tris.extend(((k-n-1,k,k-n),(k-n-1,k-1,k)))
    surf=mesh('SM_Relief_'+key,vertices,tris,uv,[],material,collision=False)
    a=place(surf,'Surveyed distant relief',0,0,0)
    a.tags=['FieldDressing'];a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
