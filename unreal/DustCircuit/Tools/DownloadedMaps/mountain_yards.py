"""Stage the two supply junctions and their approach roads using the surveyed terrain."""
import math
import random
import unreal as u

ART = "/Game/DustCircuit/Districts/Art/SM_"
SCANS = "/Game/Namaqualand/Meshes/General/NN/"
ROCK = SCANS+"SM_namaqualand_boulders_01_a_NN"
BOULDER = SCANS+"SM_namaqualand_boulder_04_NN"
BRUSH = "/Game/Namaqualand/Meshes/Foliage/NN/SM_wild_rooibos_bush_a_NN"


def dress(key, layout, ground, prop):
    rng = random.Random(714 if key=="Terrain001" else 1927)
    nodes, edges = layout["nodes"], layout["edges"]
    art = {}
    reserved = []
    # Keep the driving surface, starting lanes, and every supply stop clear.
    protected = [p[:2] for p in layout["slots"]] + layout["stops"]

    def gap(x,y,a,b):
        dx,dy=b[0]-a[0],b[1]-a[1]
        t=max(0,min(1,((x-a[0])*dx+(y-a[1])*dy)/(dx*dx+dy*dy)))
        return math.hypot(x-a[0]-t*dx,y-a[1]-t*dy)

    def place(path,label,x,y,yaw,height,blocking=True,sink=.08):
        if path not in art:
            mesh=u.EditorAssetLibrary.load_asset(path)
            assert mesh,path
            bounds=mesh.get_bounding_box()
            size=bounds.max-bounds.min
            art[path]=(mesh,max(size.z,1),max(size.x,size.y),bounds.min.z)
        mesh,h,width,base=art[path]
        scale=height*100/h
        radius=max(1.2,width*scale/200)
        if min(gap(x,y,nodes[a],nodes[b]) for a,b in edges)<6+radius:return
        if any(math.hypot(x-px,y-py)<radius+6 for px,py in protected):return
        if any(math.hypot(x-px,y-py)<radius+r for px,py,r in reserved):return
        a=prop(mesh,label,(100*x,100*y,ground(100*x,100*y)-base*scale-100*sink),yaw,(scale,)*3)
        a.static_mesh_component.set_editor_property("ld_max_draw_distance",130000 if height>=8 else 62000 if height>=2 else 25000)
        if not blocking:a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        reserved.append((x,y,radius))

    for name,cx,cy in layout["sites"]:
        if name not in ("Ridge Camp","South Spur","Relay Yard","Summit Camp"):continue
        x,y=cx/100,cy/100
        # Select clear sectors between actual roads, so cover sits to the side of the junction.
        junction=min(range(len(nodes)),key=lambda i:math.hypot(x-nodes[i][0],y-nodes[i][1]))
        rays=sorted(math.atan2(nodes[j][1]-y,nodes[j][0]-x) for a,b in edges if junction in (a,b) for j in [b if a==junction else a])
        gaps=sorted([((rays[(i+1)%len(rays)]-a)%(2*math.pi),a) for i,a in enumerate(rays)],reverse=True)
        for sector,(width,start) in enumerate(gaps[:2]):
            angle=start+width/2; ux,uy=math.cos(angle),math.sin(angle)
            def yard(asset,along,side,height):
                place(ART+asset,name+" "+asset,x+ux*along-uy*side,y+uy*along+ux*side,math.degrees(angle)+90,height)
            if sector==0:
                yard("Headframe" if key=="Terrain001" else "Dish",49,0,22)
                yard("Workshop",68,17,6.5)
                yard("Field_Genset",38,9,2.6)
                yard("Tank",66,-16,6)
            else:
                yard("Field_FreightBox",33,-2,3.3)
                yard("Field_Jersey",19,3,1.15)
                yard("Field_Jersey",22,9,1.15)
                yard("WeatherHut",50,12,4.5)
    for edge,(a,b) in enumerate(edges):
        x,y=nodes[a];dx,dy=nodes[b][0]-x,nodes[b][1]-y
        length=math.hypot(dx,dy);ux,uy=dx/length,dy/length
        for group,t in enumerate((.19,.46,.72,.88)):
            side=rng.choice((-1,1)); distance=rng.uniform(19,42)
            px=x+dx*t-uy*side*distance;py=y+dy*t+ux*side*distance
            asset=ROCK if (edge+group)%3 else BOULDER
            height=rng.uniform(2.1,4.8)
            place(asset,"Rock cut",px,py,rng.uniform(0,360),height,sink=height*.2)
            for i in range(3):
                along=rng.uniform(-16,16);across=rng.uniform(-9,12)
                place(BRUSH,"Roadside scrub",px+ux*along-uy*across,py+uy*along+ux*across,rng.uniform(0,360),rng.uniform(.7,1.8),False)
    u.log("MOUNTAIN_DRESSING "+key+" "+str(len(reserved)))

