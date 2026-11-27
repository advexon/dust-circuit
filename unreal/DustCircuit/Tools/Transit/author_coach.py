"""Build the Cinder Valley district coach from the licensed Grab3D shell. Blender 4.5 LTS.
blender -b -P author_coach.py -- <source directory> <export directory> <editable.blend>
"""
import bpy, math, sys, json, gzip, bmesh
from pathlib import Path
from mathutils import Vector, Matrix
from collections import defaultdict
source, output, blend = map(Path,sys.argv[sys.argv.index("--")+1:])
output.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.import_scene.gltf(filepath=str(source/"school-bus.glb"))
groups=defaultdict(list)
pivots={}
mats={}
meta={}
def surface(n,col,rough=.55,metal=0.,alpha=1.,em=0.):
    if n in mats:return mats[n]
    m=bpy.data.materials.new(n);m.diffuse_color=(*col,alpha);m.use_nodes=True
    node=m.node_tree.nodes.get("Principled BSDF")
    for key,val in (("Base Color",(*col,1.)),("Roughness",rough),("Metallic",metal),("Alpha",alpha),("Emission Color",(*col,1.)),("Emission Strength",em)):node.inputs[key].default_value=val
    mats[n]=m;meta[n]=dict(color=col,rough=rough,metal=metal,alpha=alpha,em=em);return m
amber=surface("FleetOchre",(.76,.36,.035),.33,.40)
navy=surface("DeepPetrol",(.017,.063,.074),.44,.32)
alum=surface("BrushedAlloy",(.35,.40,.40),.32,.82)
trim=surface("RubberSeal",(.022,.026,.027),.76)
vinyl=surface("WovenVinyl",(.105,.165,.154),.83)
piping=surface("StitchedEdge",(.27,.34,.31),.75)
ivory=surface("Headliner",(.64,.63,.53),.72)
paper=surface("CreamLetter",(.91,.78,.53),.55,.05)
belt=surface("SeatWebbing",(.048,.058,.054),.93)
dial=surface("InstrumentBlack",(.013,.021,.018),.40)
lamp=surface("CabinLens",(.90,.80,.56),.28,0.,1.,1.2)
red=surface("SignalRed",(.65,.025,.018),.32,0,1.,.32)
glass=surface("Glazing",(.14,.24,.24),.11,.05,.15)
for o in list(bpy.context.scene.objects):
    if o.type!="MESH":continue
    name=o.name.removeprefix("school-bus_")
    if name=="door_windows":bpy.data.objects.remove(o,do_unlink=True);continue
    if name=="body":
        groups["Body"].append(o);m=o.data.materials[0]
        m.name="CoachPaint";mats[m.name]=m
        meta[m.name]=dict(color=(.66,.36,.06),rough=.44,metal=.18,alpha=1,em=0,base="school-bus_body_basecolor",normal="school-bus_body_normal",orm="school-bus_body_metallic-school-bus_body_roughness")
    else:
        gr={"windows":"Window","wheel_fl":"WheelFL","wheel_fr":"WheelFR","wheel_rl":"WheelRL","wheel_rr":"WheelRR","stop_arm":"Stop","warning_lights_amber":"Amber","warning_lights_red":"Red"}.get(name,"Body")
        if gr.startswith("Wheel"):
            bb=[o.matrix_world@Vector(x) for x in o.bound_box];pivots[gr]=(min(x.x for x in bb)/2+max(x.x for x in bb)/2,(min(x.y for x in bb)+max(x.y for x in bb))/2,.50)
        if gr=="Stop":pivots[gr]=(1.24,-2.58,1.47)
        groups[gr].append(o)
        for i,m in enumerate(o.data.materials):
            nm=m.name.lower()
            if "glass" in nm:mat=glass
            elif "tire" in nm:mat=trim
            elif "signal_coral" in nm:mat=red
            elif "signal_peach" in nm:mat=amber
            elif "roof" in nm:mat=alum
            elif "paint" in nm:mat=amber
            else:mat=trim
            o.data.materials[i]=mat
def add(g,o,mat):
    o.data.materials.append(mat);groups[g].append(o);return o
def cube(g,n,c,d,m,r=.025):
    bpy.ops.mesh.primitive_cube_add(size=1,location=c);o=bpy.context.object;o.name=n
    for v in o.data.vertices:v.co=Vector(tuple(v.co[i]*d[i] for i in range(3)))
    if r:
        b=o.modifiers.new("Rolled edges","BEVEL");b.width=r;b.segments=3
        o.modifiers.new("Face normals","WEIGHTED_NORMAL")
    return add(g,o,m)
def tube(g,n,points,r,m,closed=False):
    c=bpy.data.curves.new(n,"CURVE");c.dimensions="3D";c.resolution_u=2;c.bevel_depth=r;c.bevel_resolution=3
    s=c.splines.new("POLY");s.points.add(len(points)-1)
    for pt,p in zip(s.points,points):pt.co=(*p,1)
    s.use_cyclic_u=closed;o=bpy.data.objects.new(n,c);bpy.context.collection.objects.link(o);return add(g,o,m)
def loft(g,n,sections,m):
    # Rounded rectangle profiles support individual cushion thickness and taper.
    verts=[];faces=[]
    for x,y,z,w,d,r in sections:
        for sx,sy,phi in [(1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)]:
            for j in range(6):
                a=math.radians(phi+j*18);verts.append((x+sx*(w*.5-r)+r*math.cos(a),y+sy*(d*.5-r)+r*math.sin(a),z))
    stride=24
    faces.append(tuple(range(stride-1,-1,-1)))
    for k in range(len(sections)-1):
        for i in range(stride):faces.append((k*stride+i,k*stride+(i+1)%stride,(k+1)*stride+(i+1)%stride,(k+1)*stride+i))
    faces.append(tuple(range((len(sections)-1)*stride,len(sections)*stride)))
    mesh=bpy.data.meshes.new(n);mesh.from_pydata(verts,[],faces);mesh.update()
    for f in mesh.polygons:f.use_smooth=True
    o=bpy.data.objects.new(n,mesh);bpy.context.collection.objects.link(o);return add(g,o,m)
def circle(g,n,c,rx,rz,mat,thick,angle=0):
    return tube(g,n,[(c[0]+rx*math.cos(t),c[1]+math.sin(angle)*rz*math.sin(t),c[2]+math.cos(angle)*rz*math.sin(t)) for t in [i*math.tau/48 for i in range(48)]],thick,mat,True)
def textpart(g,n,s,c,scale,rot,m):
    font=bpy.data.curves.new(n,"FONT");font.body=s;font.align_x="CENTER";font.align_y="CENTER";font.size=scale;font.resolution_u=3
    o=bpy.data.objects.new(n,font);bpy.context.collection.objects.link(o);o.location=c;o.rotation_euler=rot;return add(g,o,m)
# True apertures through the exterior shell preserve the artist's baked UVs.
# BMesh trims only the geometry inside each aperture bounding box.
body=groups["Body"][0]
bm=bmesh.new();bm.from_mesh(body.data);bm.transform(body.matrix_world);bm.normal_update()
holes=[]
for side in (-1,1):
    bounds=(-1.38,-.99) if side<0 else (.99,1.38)
    for i in range(10):
        y=-2.55+.76*i;holes.append((bounds[0],y,1.82,bounds[1],y+.64,2.54))
    if side>0:holes.append((.99,-3.34,1.76,1.38,-2.77,2.53))
holes += [(-.855,-3.73,1.991,.855,-3.42,2.63),(-1.39,-3.405,.65,-.92,-2.748,2.64),(-.86,5.33,1.94,.86,5.50,2.59)]
for h in holes:
    sel=list(bm.faces)
    for axis in range(3):
        lower,upper=h[axis],h[axis+3]
        sel=[f for f in sel if max(v.co[axis] for v in f.verts)>=lower and min(v.co[axis] for v in f.verts)<=upper]
    for axis,index,pos in [(0,0,1),(0,3,-1),(1,1,1),(1,4,-1),(2,2,1),(2,5,-1)]:
        if not sel:break
        v0=Vector((0,0,0));v0[axis]=h[index];n=Vector((0,0,0));n[axis]=pos
        geom=set(sel)
        for f in sel:geom.update(f.edges);geom.update(f.verts)
        result=bmesh.ops.bisect_plane(bm,geom=list(geom),plane_co=v0,plane_no=n,dist=.00002)
        sel=[f for f in result["geom"] if isinstance(f,bmesh.types.BMFace) and (f.calc_center_median()[axis]-v0[axis])*pos>=-.00003]
    if sel:bmesh.ops.delete(bm,geom=sel,context="FACES")
bm.to_mesh(body.data);bm.free();body.parent=None;body.matrix_world=Matrix.Identity(4)
# Aisle and ribbed rubber tread, laminated lower wall, luggage/light rails.
cube("Body","Aisle rubber deck",(0,.89,.82),(2.22,8.88,.10),trim)
for x in (-.17,-.11,-.055,0,.055,.11,.17):cube("Body","Extruded tread",(x,1.28,.877),(.012,7.92,.012),belt,.002)
for side in (-1,1):
    cube("Body","Inner wall liner",(side*1.13,1.11,1.32),(.065,8.05,.89),ivory)
    for j in range(4):cube("Body","Fluorescent diffuser",(side*.69,-1.82+j*1.92,2.94),(.069,1.14,.036),lamp,.015)
    tube("Body","Overhead grab rail",[(side*.47,-2.3,2.57),(side*.47,-2.3,2.75),(side*.47,4.9,2.75),(side*.47,4.9,2.57)],.028,alum)
    for j in range(8):
        y=-1.87+j*.91;x=side*.68;w=.83
        loft("Body","Vinyl bench cushion",[(x,y,1.185,w-.04,.46,.06),(x,y,1.22,w,.50,.075),(x,y+.017,1.298,w-.014,.455,.055)],vinyl)
        loft("Body","Foam seat back",[(x,y+.222,1.25,w,.11,.035),(x,y+.26,1.63,w,.125,.045),(x,y+.285,1.82,w-.095,.15,.061),(x,y+.284,1.87,w-.15,.125,.05)],vinyl)
        tube("Body","Seam piping",[(x-w*.43,y+.20,1.35),(x-w*.43,y+.223,1.72),(x-w*.35,y+.234,1.78),(x+w*.35,y+.234,1.78),(x+w*.43,y+.223,1.72),(x+w*.43,y+.20,1.35)],.009,piping)
        tube("Body","Bent steel seat frame",[(x-.28,y-.12,.89),(x-.28,y+.18,1.17),(x+.28,y+.18,1.17),(x+.28,y-.12,.89)],.022,alum)
        for b in (-.19,.19):
            tube("Body","Lap webbing",[(x+b-.09,y+.16,1.30),(x+b+.03,y-.08,1.308),(x+b+.12,y-.15,1.30)],.013,belt)
            cube("Body","Buckle",(x+b+.032,y-.075,1.328),(.048,.068,.023),alum,.006)
# Driver seat, dashboard binnacle and instrument faces; separate rotating controls.
loft("Body","Operator seat",[(.52,-2.79,1.22,.48,.46,.07),(.52,-2.79,1.36,.53,.50,.085),(.52,-2.80,1.40,.49,.46,.08)],vinyl)
loft("Body","Driver back",[(.52,-2.54,1.31,.49,.14,.05),(.52,-2.46,1.69,.48,.155,.05),(.52,-2.43,1.98,.40,.13,.045)],vinyl)
cube("Body","Floating dashboard upper",(0,-3.40,1.78),(2.10,.39,.23),navy,.083)
cube("Body","Binnacle",(.52,-3.245,1.85),(.74,.18,.29),trim,.06)
for i,(x,r) in enumerate([(.355,.082),(.54,.095),(.719,.075)]):
    c=(x,-3.145,1.86);circle("Body","Gauge rim",c,r,r,alum,.009)
    for j in range(11):
        a=math.radians(148+j*25);tube("Body","Dial graduation",[(x+r*.76*math.cos(a),-3.135,1.86+r*.76*math.sin(a)),(x+r*.90*math.cos(a),-3.135,1.86+r*.90*math.sin(a))],.003,ivory)
    g="Needle" if i==1 else "Body"
    tube(g,"Instrument pointer",[c,(x-.048,-3.132,1.824)],.004,red)
    if i==1:pivots[g]=c
for i in range(6):cube("Body","Climate rocker",(-.47+i*.071,-3.192,1.78),(.045,.078,.032),trim,.008)
for i in range(2):
    g="PedalGas" if i==0 else "PedalBrake";px=.43+.17*i
    pivots[g]=(px,-3.29,.96)
    tube(g,"Pedal linkage",[pivots[g],(px,-3.22,1.025)],.018,alum)
    cube(g,"Ribbed floor pedal",(px,-3.21,1.028),(.11 if i==0 else .145,.14,.032),trim,.014)
    for j in range(4):cube(g,"Pedal tread",(px,-3.26+j*.029,1.05),(.092 if i==0 else .124,.009,.009),piping,.003)
wheel_c=(.52,-3.103,1.87)
circle("Steer","Leather steering rim",wheel_c,.207,.207,trim,.023,-.59);pivots["Steer"]=wheel_c
for a in (math.pi/6,5*math.pi/6,1.5*math.pi):
    tube("Steer","Steering spoke",[wheel_c,(wheel_c[0]+.195*math.cos(a),wheel_c[1]-.105*math.sin(a),wheel_c[2]+.158*math.sin(a))],.018,alum)
cube("Steer","Steering boss",wheel_c,(.105,.069,.087),trim,.028)
# Folding curbside door leaves and stairwell.
for i in range(2):
    g="DoorA" if i==0 else "DoorB";y=-3.40+.328*i; pivots[g]=(-1.195,y if i==0 else y+.328,1.65)
    for yy in (y+.024,y+.303):cube(g,"Door stiles",(-1.195,yy,1.66),(.052,.036,1.97),trim,.009)
    for zz in (.70,1.53,2.62):cube(g,"Glazing rails",(-1.195,y+.164,zz),(.052,.32,.054),amber,.01)
    for zz,h in ((1.11,.76),(2.08,1.02)):cube(g,"Safety glass",(-1.192,y+.164,zz),(.021,.251,h),glass,.008)
for x,z in [(-1.12,.44),(-.94,.63),(-.78,.81)]:
    cube("Body","Entry tread",(x,-3.075,z),(.20,.59,.05),trim,.008)
    cube("Body","Anti-slip nosing",(x-.08,-3.075,z+.023),(.039,.59,.025),amber,.007)
for i in range(2):
    g="WiperL" if i==0 else "WiperR";x=.47 if i==0 else -.43
    pivots[g]=(x,-3.646,1.98)
    tube(g,"Wiper arm",[pivots[g],(x+.14,-3.649,2.16),(x+.30,-3.65,2.32)],.010,trim)
    tube(g,"Wiper blade",[(x+.08,-3.655,2.10),(x+.43,-3.655,2.45)],.014,trim)
for side in (-1,1):
    rot=(math.pi/2,0,side*math.pi/2)
    cube("Body","Fleet stripe",(side*1.234,1.0,1.37),(.012,6.63,.25),navy,.004)
    textpart("Body","Fleet logotype","C I N D E R    V A L L E Y    /    07",(side*1.246,.91,1.37),.15,rot,paper)
# Metadata stores actual material slot assignments and correct split normals.
def coord(p):return [-p.y,-p.x,p.z]
def vec(p):return [round(k,5) for k in p]
assets={}
deps=bpy.context.evaluated_depsgraph_get()
for group,objs in groups.items():
    sections=defaultdict(lambda:dict(pos=[],normal=[],uv=[],tri=[]));lookup=defaultdict(dict)
    pivot=Vector(pivots.get(group,(0,0,0)))
    for o in objs:
        ob=o.evaluated_get(deps);me=ob.to_mesh();me.calc_loop_triangles()
        M=ob.matrix_world.copy();N=M.to_3x3().inverted_safe().transposed()
        for t in me.loop_triangles:
            mat=me.materials[t.material_index].name; section=sections[mat];ids=[]
            for k in t.loops:
                v=me.vertices[me.loops[k].vertex_index]
                pos=vec([a*100 for a in coord(M@v.co-pivot)])
                norm=vec(coord((N@me.corner_normals[k].vector).normalized()))
                uvv=me.uv_layers.active.data[k].uv if me.uv_layers.active else (.50,.50)
                uv=vec([uvv[0],1-uvv[1]])
                key=tuple(pos+norm+uv)
                if key not in lookup[mat]:
                    lookup[mat][key]=len(section["pos"]);section["pos"].append(pos);section["normal"].append(norm);section["uv"].append(uv)
                ids.append(lookup[mat][key])
            if len(set(ids))==3:section["tri"].append(ids)
        ob.to_mesh_clear()
    with gzip.open(output/(group+".json.gz"),"wt",encoding="utf-8") as f:json.dump(sections,f,separators=(",",":"))
    assets[group]=dict(pivot=vec([k*100 for k in coord(pivot)]),triangles=sum(len(s["tri"]) for s in sections.values()),materials=list(sections))
for im in bpy.data.images:
    if im.packed_file:
        (output/(im.name+".jpg")).write_bytes(im.packed_file.data)
(output/"coach.json").write_text(json.dumps(dict(meshes=assets,materials=meta),indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(blend),compress=True)
print("COACH_EXPORT",sum(v["triangles"] for v in assets.values()),list(assets))
