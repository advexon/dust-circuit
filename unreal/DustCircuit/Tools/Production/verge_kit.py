"""Original evergreen, dry grass, heather and road furniture batches. UV0 is local to each blade."""
import math
from random import Random
import unreal as u
import industrial_detail as kit
from author_world_finish import Graph, art, prop, st, lib

root=art+"Verge"
lib.make_directory(root)

def tint(rgb,s):
    return tuple(min(1,c*s) for c in rgb)

def bake_mesh(batch,name,mat):
    old=kit.ROOT
    try:
        kit.ROOT=root
        mesh=batch.bake(name)
        mesh.set_material(0,mat)
        assert lib.save_loaded_asset(mesh,False)
        return mesh
    finally:
        kit.ROOT=old

def leaf_mat():
    g=Graph(root+'/M_AlpineLeaf')
    g.mat.set_editor_property('two_sided',True)
    v=g.node(u.MaterialExpressionVertexColor,-1000,-300)
    tex=g.tex(art+'T_MountainGrain',st.SAMPLERTYPE_LINEAR_COLOR,100,g.uv('float2(P.x+.81*P.y,P.z+.5*P.y)/76.',100))
    g.put(g.custom("return V*clamp(.38+F.r*.76+F.g*.45,.38,1.45);",[("V",v,""),("F",tex,"RGB")],3,-240,-247),prop.MP_BASE_COLOR)
    g.put(g.custom("return .75+.23*F;",[("F",tex,"G")],1,-230,80),prop.MP_ROUGHNESS)
    g.finish()
    return g.mat

def fir(seed,snow):
    m=kit.Batch()
    r=Random(seed)
    m.tube(0,0,-85,465,18,(.068,.04,.019),8)
    m.tube(0,0,370,706,10,(.08,.057,.03),7)
    # Each whorl has a broken silhouette and darker lower branches.
    for j in range(16):
        t=j/16.
        boughs=round(11-5*t)
        angle=r.uniform(0,math.tau)
        for i in range(boughs):
            a=angle+i*math.tau/boughs+r.uniform(-.18,.18)
            c,s=math.cos(a),math.sin(a)
            length=r.uniform(.66,1.18)*(241*(1.-t)**.88+17.)
            height=218+j*56+r.uniform(-21.,21.)
            ztip=height-r.uniform(.32,.7)*length
            width=.26*length+8.
            green=tint((.026,.075,.054),r.uniform(.5,1.22)*(.67+.56*t))
            def p(d,w,z):
                return (length*c*d-s*width*w,length*s*d+c*width*w,height*(1-d)+ztip*d+z)
            for sign in (-1,1):
                m.quad(p(.0,0,14),p(.34,sign*1.06,-9),p(.95,sign*.18,-2),p(.68,0,9),green)
                for k in range(4):
                    d=.06+.184*k
                    w=sign*(1.-.15*k)
                    sag=r.uniform(13.,49.)*(1.-t*.58)
                    m.quad(p(d,0,6),p(d+.17,w*.71,-sag*.44),p(d+.36,w,-sag),
                           p(d+.27,0,-2.),tint(green,r.uniform(.53,1.25)))
            white=tint((.55,.67,.76),r.uniform(.59,1.12))
            if snow and r.random() < .52+.44*t:
                for sign in (-1,1):
                    m.quad(p(.02,0,23),p(.29,sign*.83,3),p(.86,sign*.41,-8),p(.67,0,17),white)
    return m

def tuft(seed,palette):
    m=kit.Batch()
    r=Random(seed)
    for j in range(23):
        x,y=r.uniform(-176,176),r.uniform(-82,82)
        h=r.uniform(18,46)
        hue=tint(r.choice(palette),r.uniform(.69,1.14))
        for k in range(14):
            a=r.uniform(0,math.tau)
            c,s=math.cos(a),math.sin(a)
            px,py=x+r.uniform(-7.,7.),y+r.uniform(-7.,7.)
            blade=h*r.uniform(.56,1.34)
            lean=r.uniform(.16,.93)*blade
            w=r.uniform(.69,1.89)
            tx,ty=px+lean*c+blade*.12,py+lean*s
            m.quad((px-s*w,py+c*w,-8),(px+s*w,py-c*w,-8),
                   (tx+s*.11,ty-c*.11,blade),(tx-s*.11,ty+c*.11,blade-.51),
                   tint(hue,r.uniform(.58,1.19)))
    return m

def reflector():
    m=kit.Batch()
    m.box((0,0,34),(8,10,116),kit.ZINC)
    m.box((0,0,87),(10,12,31),kit.INK)
    for d in [-1,1]:
        m.box((d*5.5,0,87),(1.4,9,16),kit.SAFETY if d<0 else kit.IVORY)
    m.box((0,0,105),(12,14,7),kit.IVORY)
    return m

def floodlight():
    m=kit.Batch()
    m.tube(0,0,-95,1598,14,kit.METAL,12)
    m.tube(0,0,-72,262,24,kit.INK,12)
    m.tube(0,0,155,25,26,kit.SAFETY,12)
    m.box((0,0,1351),(28,414,18),kit.ZINC)
    m.box((0,0,1477),(21,416,21),kit.INK)
    for j in range(6):
        y=j*68-170
        m.box((0,y,1420),(21,10,239),kit.METAL)
        for z in (1391,1454,1517):
            m.box((11,y,z),(49,60,52),kit.INK)
            m.box((37,y,z),(5,53,46),(.46,.48,.48))
            for d in range(3):
                m.box((41,y-17+17*d,z),(6,1.6,46),kit.METAL)
    return m

def grandstand():
    # One 23 metre section, with a roof cantilevered over the front rows.
    m=kit.Batch()
    for x in range(-1080,1081,540):
        m.box((x,295,320),(23,27,1180),kit.METAL)
        m.box((x,-272,33),(16,16,462),kit.ZINC)
        m.box((x,-62,870),(22,863,32),kit.INK)
        for j in range(8):
            m.box((x,-256+j*78,87+j*55),(26,92,61),kit.METAL)
    for i in range(8):
        y,z=-256+i*78,129+i*55
        m.box((0,y,z),(2220,80,25),kit.ZINC)
        m.box((0,y+32,z+21),(2220,14,64),kit.METAL)
        for j in range(-19,20):
            if j in (-11,0,11):continue
            colour=(.035,.124,.172) if i<5 else kit.SAFETY
            m.box((j*55,y,z+31),(49,43,33),colour)
            m.box((j*55,y+22,z+59),(49,9,43),colour)
    m.box((0,-60,901),(2290,890,25),kit.ZINC)
    m.box((0,-493,876),(2298,25,74),kit.INK)
    m.box((0,-510,894),(2298,11,17),kit.SAFETY)
    m.box((0,-293,211),(2250,11,11),kit.ZINC)
    for i in range(-7,8):
        m.box((i*157,-293,165),(7,7,110),kit.METAL)
    return m

def foothills():
    # Two overlapping ridgelines. Uneven shoulders catch the low afternoon sun.
    ridge=kit.Batch()
    rings,rows=768,34
    def point(i,j):
        a=math.tau*(i%rings)/rings
        t=j/rows
        v=a+.034*math.sin(7*a+4*t)+.018*math.cos(19*a+t*8)
        r=36900+48200*t+3100*math.sin(a*7+t)+1470*math.cos(a*11+5*t)
        crest=math.sin(v*5+.27)+.64*math.sin(v*9)+.29*math.sin(v*23)+.17*math.sin(v*71)
        # Break the long mirrored slopes with progressively smaller gullies.
        s=v+.012*math.sin(v*32+13*t)+.004*math.sin(v*94-21*t)
        gullies=.5-abs(math.sin(24*s+4*t)+.35*math.sin(53*s-11*t))
        broken=237*math.cos(123*v+16*t)+143*math.sin(219*s+37*t)+83*math.cos(284*v-47*t)
        weight=math.sin(t*math.pi)**1.27
        z=-3250+weight*(11700+3540*crest+1520*gullies+broken+840*math.cos(39*v+t*11))
        return r*math.cos(a),r*math.sin(a),z
    # A continuous indexed surface shares normals across the silhouette and
    # the last segment closes on the first. Material sampling uses world space.
    for j in range(rows+1):
        for i in range(rings):
            p=point(i,j)
            ridge.points.append(p)
            ridge.colors.append((*kit.METAL,1.))
            ridge.uv.append((p[0]/25000,p[1]/25000))
            if j:
                a=(j-1)*rings+i
                b=(j-1)*rings+(i+1)%rings
                ridge.triangles.extend(((a,b+rings,a+rings),(a,b,b+rings)))
    return ridge

def bluff_material():
    g=Graph(root+'/M_Upland')
    g.mat.set_editor_property('two_sided',True)
    rock=g.tex(art+'T_caldera_color',st.SAMPLERTYPE_COLOR,10,
               g.uv('float2(P.x-.75*P.z,P.y-.6*P.z)/4630.',10))
    wash=g.tex(art+'T_MountainGrain',st.SAMPLERTYPE_LINEAR_COLOR,290,
               g.uv('float2(.8*P.x+.6*P.y,.8*P.y-.6*P.x-.25*P.z)/22700.',290))
    g.put(g.custom("""
float edge=smoothstep(2190.,10200.,P.z+(W.r-.5)*13500.);
float3 base=lerp(float3(.033,.059,.039),float3(.140,.145,.153),edge);
return base*(.62+W.g*.74)*clamp(.59+2.32*Rock,.52,1.65);
""",[('Rock',rock,'RGB'),('W',wash,'RGB'),('P',g.pos,'')],3,-210,-180),prop.MP_BASE_COLOR)
    g.put(g.custom("""
float dist=length(P.xy)*.00001;
return float3(.065,.092,.129)*smoothstep(.36,1.4,dist);
""",[('P',g.pos,'')],3,-210,370),prop.MP_EMISSIVE_COLOR)
    g.put(g.custom("return .74+R*.23;",[('R',wash,'R')],1,-210,120),prop.MP_ROUGHNESS)
    g.finish()
    return g.mat

def bake():
    mat=leaf_mat()
    colours=[[(.28,.204,.095),(.39,.267,.119),(.13,.135,.043)],
             [(.073,.113,.04),(.16,.19,.038),(.25,.191,.076)],
             [(.09,.089,.049),(.175,.143,.079),(.29,.23,.15)]]
    result={k:bake_mesh(tuft(382+j,p),k,mat) for j,(k,p) in enumerate(zip(('Straw','Grass','Sedge'),colours))}
    result['SnowFir']=bake_mesh(fir(77,True),'SnowFir',mat)
    result['Pine']=bake_mesh(fir(142,False),'Pine',mat)
    result['Post']=bake_mesh(reflector(),'PassMarker',kit.PAINT)
    result['Tower']=bake_mesh(floodlight(),'Floodlights',kit.PAINT)
    result['Stand']=bake_mesh(grandstand(),'RaceStand',kit.PAINT)
    result['Hills']=bake_mesh(foothills(),'Upland',bluff_material())
    return result
