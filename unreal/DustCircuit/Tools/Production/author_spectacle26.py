"""Give the four open districts the landmarks, skies and ground promised by their key art.

Ember Caldera gets an erupting volcano, lava falls and glowing crust. Tidebreak Port gets a real
harbour mouth with berthed ships and quay cranes. Cinder Basin gets sunset mesas and arches, and
Whiteout Relay gets alpenglow and cracked lake ice. Everything new stands outside the driving
square and has no collision, so roads, starts, routes and physics are unchanged.

Run bake_fissures.py first, then this file with the PythonScript commandlet. Safe to run again.
"""
from math import atan2, cos, exp, hypot, pi, radians, sin, tau
from pathlib import Path
from random import Random
import os
import sys
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0] = [str(project/"Tools/Production"), str(project/"Tools/DepotArt")]
import industrial_detail as kit
import skyline_kit as skyline
import author_world_finish as ground
from author_visual23 import FIELD, SCREE, triple, data_texture, surface_layer
from author_world_finish import Graph, art, asset, lib, edit, prop, st
from verge_kit import bake_mesh

FISSURES = art+'T_Fissures'
SPOT = art+'Verge/'
TAG = 'CircuitSpectacle26'
MAPS = '/Game/DustCircuit/Districts/Royale/'
# Metres. The caldera's sun sets beside the volcano so its near face stays dark.
VOLCANO = (-1250., -3350., 1980.)
QUAY = -999.6
SEA = -4.2

# key: temperature, elevation, yaw, sun, fill, fill tint, haze, haze limit, haze colour, exposure,
# saturation, contrast, then the sky: zenith, mid, horizon, lit cloud, shaded cloud, cloud cover.
LOOK = {
    'CinderBasin': dict(temp=3750, angle=14, yaw=78, sun=8.4, fill=1.30, tint=(1., .90, .84), haze=.0050, limit=.40,
        air=(.78, .41, .20), exposure=-.22, sat=1.02, contrast=1.09,
        zenith=(.10, .17, .33), mid=(.62, .33, .22), horizon=(1.55, .66, .20), lit=(1.75, .72, .30), shade=(.23, .15, .20), cover=.47),
    'WhiteoutRelay': dict(temp=4250, angle=14, yaw=-53, sun=6.6, fill=1.18, tint=(.78, .90, 1.), haze=.0074, limit=.42,
        air=(.42, .50, .72), exposure=-.12, sat=1.0, contrast=1.08,
        zenith=(.10, .20, .46), mid=(.34, .42, .68), horizon=(1.02, .66, .66), lit=(1.35, .79, .74), shade=(.24, .28, .43), cover=.52),
    'TidebreakPort': dict(temp=6700, angle=27, yaw=29, sun=4.6, fill=1.35, tint=(.88, .97, 1.), haze=.0066, limit=.38,
        air=(.17, .225, .265), exposure=-.16, sat=1.06, contrast=1.17,
        zenith=(.050, .085, .125), mid=(.15, .205, .245), horizon=(.34, .41, .44), lit=(.46, .53, .55), shade=(.10, .13, .16), cover=.31),
    'EmberCaldera': dict(temp=3100, angle=12, yaw=112, sun=4.4, fill=1.0, tint=(1., .80, .78), haze=.0058, limit=.34,
        air=(.30, .095, .055), exposure=-.88, sat=1.03, contrast=1.10,
        zenith=(.050, .034, .085), mid=(.20, .062, .085), horizon=(1.15, .28, .055), lit=(.95, .22, .07), shade=(.060, .036, .055), cover=.42),
}
SUFFIX = {'CinderBasin': 'cinder', 'WhiteoutRelay': 'relay', 'TidebreakPort': 'port', 'EmberCaldera': 'caldera'}


def smooth(x):
    x = min(1., max(0., x))
    return x*x*(3.-2.*x)


# ---------------------------------------------------------------- skies

PLUME = """
// The column stands over the crater in world space, so it stays put as the car moves.
float2 vent=float2(VX,VY)*100.-Eye.xy;
float2 away=normalize(vent);
float reach=dot(d.xy,away);
if(reach>.05){
    float3 hit=Eye+d*(length(vent)/reach);
    float side=dot(hit.xy-float2(VX,VY)*100.,float2(-away.y,away.x))*.01;
    float rise=hit.z*.01-VZ;
    float up=max(rise,0.);
    float bend=.00021*up*up;
    float width=95.+.40*up;
    float2 roll=float2(side-bend,rise-Clock*17.)/2900.;
    float3 puff=PlumeMap.SampleLevel(PlumeMapSampler,roll,0).rgb;
    float3 fine=PlumeMap.SampleLevel(PlumeMapSampler,roll*3.7+.31,0).rgb;
    float shape=1.-abs(side-bend)/width+(puff.b-.5)*1.25+(fine.b-.5)*.42;
    float mass=smoothstep(.12,.52,shape)*smoothstep(-50.,40.,rise)*(1.-smoothstep(1700.,3300.,up));
    float under=exp(-up/330.);
    float body=saturate(.30+1.1*(puff.b-.35)+.55*(fine.b-.5));
    float3 smoke=lerp(float3(.022,.017,.023),float3(.17,.105,.105),body);
    smoke+=float3(1.9,.36,.045)*under*(.18+1.5*body*body);
    smoke+=float3(.55,.15,.05)*saturate(1.-abs(side-bend)/width)*exp(-up/900.)*body;
    float jet=exp(-abs(side)/(20.+.13*up))*exp(-up/150.)*smoothstep(-30.,10.,rise);
    sky=lerp(sky,smoke,mass*.97)+float3(9.,2.1,.28)*jet*(.45+fine.b);
    sky+=float3(1.05,.20,.03)*exp(-length(float2(side,rise))/470.);
}
"""


def dome(key):
    look = LOOK[key]
    g = Graph(art+'M_Sky_'+SUFFIX[key])
    g.mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    g.mat.set_editor_property('two_sided', True)
    g.mat.set_editor_property('is_sky', True)
    ray = g.node(u.MaterialExpressionCameraVectorWS, -1720, 180)
    timer = g.node(u.MaterialExpressionTime, -1720, 460)
    uv = g.custom("""
float3 d=-normalize(Ray);
return d.xy*(.155/(.115+max(d.z,0.)))+float2(.0011,.0004)*Clock;
""", [('Ray', ray, ''), ('Clock', timer, '')], 2, -1320, 130)
    sheet = g.tex(FIELD, st.SAMPLERTYPE_MASKS, 100, uv)
    wisps = g.tex(FIELD, st.SAMPLERTYPE_MASKS, 420, g.custom(
        'return U*float2(2.9,3.4)+.37;', [('U', uv, '')], 2, -1120, 420))
    a, b = radians(look['angle']), radians(look['yaw'])
    axis = triple((-cos(a)*cos(b), -cos(a)*sin(b), sin(a)))
    code = """
float3 d=-normalize(Ray);
float h=max(0.,d.z);
float facing=saturate(dot(d,SUN));
float level=saturate(dot(normalize(d.xy+1e-5),normalize(SUN.xy))*.5+.5);
float3 sky=lerp(MID,ZENITH,smoothstep(.10,.62,h));
sky=lerp(HORIZON*lerp(.42,1.,level*level),sky,smoothstep(-.01,.25,h));
float form=Layer.r+.30*(Wisp.r-.5)+.11*(Layer.b-.5);
float cover=smoothstep(COVER-.06,COVER+.17,form);
float light=saturate(.10+Layer.g*.95+.35*(Wisp.g-.5)-.24*Layer.r);
// Low sun lights cloud undersides from the side it sets on.
light*=lerp(.42,1.28,level);
float3 cloud=lerp(SHADE,LIT,light);
cloud+=LIT*pow(facing,9.)*(.30+light*.8);
sky=lerp(sky,cloud,cover*smoothstep(.0,.12,h)*.95);
float glow=pow(facing,6.)*.24+pow(facing,48.)*.62+pow(facing,600.)*1.2;
sky+=LIT*(glow+smoothstep(.99990,.99997,facing)*14.)*(1.-cover*.80);
PLUME
return max(.004,lerp(sky,HAZE,.30*(1.-smoothstep(-.02,.075,h))));
""".replace('PLUME', PLUME if key == 'EmberCaldera' else '')
    for name, val in (('SUN', axis), ('MID', triple(look['mid'])), ('ZENITH', triple(look['zenith'])),
                      ('HORIZON', triple(look['horizon'])), ('LIT', triple(look['lit'])), ('SHADE', triple(look['shade'])),
                      ('COVER', str(look['cover'])), ('HAZE', triple([v*1.2 for v in look['air']])),
                      ('VX', '%.1f' % VOLCANO[0]), ('VY', '%.1f' % VOLCANO[1]), ('VZ', '%.1f' % (VOLCANO[2]-70.))):
        code = code.replace(name, val)
    ins = [('Ray', ray, ''), ('Layer', sheet, 'RGB'), ('Wisp', wisps, 'RGB')]
    if key == 'EmberCaldera':
        eye = g.node(u.MaterialExpressionCameraPositionWS, -1720, 700)
        cloud = g.node(u.MaterialExpressionTextureObject, -1100, 800)
        cloud.texture = asset(FISSURES)
        cloud.sampler_type = st.SAMPLERTYPE_MASKS
        ins += [('Eye', eye, ''), ('Clock', timer, ''), ('PlumeMap', cloud, '')]
    g.put(g.custom(code, ins, 3, -365, -42), prop.MP_EMISSIVE_COLOR)
    g.finish()
    return g.mat


# ---------------------------------------------------------------- ground

LAVA = """
float open=saturate(1.-Road*2.6);
float zone=smoothstep(.50,.64,Zone)*open;
float seam=smoothstep(.90,.985,Crack.r+.05*(Crack.b-.5));
float hair=smoothstep(.93,1.,Fine.g)*smoothstep(.58,.92,Crack.r);
float halo=pow(saturate(Crack.r),7.);
float pulse=.72+.28*sin(Clock*.55+Crack.b*19.+P.x*.0004);
"""


def base_input(g, slot):
    node = edit.get_material_property_input_node(g.mat, slot)
    assert node, (g.mat.get_name(), slot)
    return node


def overlay(name):
    """Continue an existing ground graph after its original scan and weather layers."""
    g = object.__new__(Graph)
    g.mat = asset(art+name)
    g.pos = g.node(u.MaterialExpressionWorldPosition, -1890, 2230)
    return g


def caldera_ground():
    g = overlay('M_Field_Ground_caldera')
    clock = g.node(u.MaterialExpressionTime, -1700, 2100)
    crack = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2300, g.uv('float2(.93*P.x+.37*P.y,.93*P.y-.37*P.x)/21500.', 2300))
    fine = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2550, g.uv('float2(.6*P.x-.8*P.y,.8*P.x+.6*P.y)/5200.', 2550))
    zone = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2800, g.uv('P.xy/98000.+.13', 2800))
    road = g.tex(art+'T_Field_Tracks_caldera', st.SAMPLERTYPE_MASKS, 3050, g.uv('P.xy/240000.+.5', 3050))
    ins = [('P', g.pos, ''), ('Clock', clock, ''), ('Crack', crack, 'RGB'), ('Fine', fine, 'RGB'), ('Zone', zone, 'B'), ('Road', road, 'R')]
    source = base_input(g, prop.MP_BASE_COLOR)
    color = g.custom(LAVA+"""
float grey=dot(Source,float3(.3,.59,.11));
// Ash over basalt. Roads keep a paler, dustier surface so they still read at speed.
float3 ash=lerp(grey.xxx*float3(.92,.86,.87),Source,.30)*lerp(.40,.86,saturate(Road*1.7));
float crust=smoothstep(.15,.85,Fine.g);
ash*=lerp(1.,lerp(.86,.38,crust),zone);
return ash*(1.-zone*saturate(seam+hair)*.9);
""", [('Source', source, '')]+ins, 3, 60, 2200)
    g.put(color, prop.MP_BASE_COLOR)
    glow = g.custom(LAVA+"""
float3 hot=lerp(float3(2.3,.20,.012),float3(8.5,2.3,.24),seam*seam);
float3 e=hot*seam*1.15+float3(2.6,.30,.018)*hair*.75+float3(.40,.040,.004)*halo;
return e*zone*pulse;
""", ins, 3, 60, 2500)
    g.put(glow, prop.MP_EMISSIVE_COLOR)
    g.finish()


def relay_ground():
    g = overlay('M_Field_Ground_relay')
    crack = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2300, g.uv('float2(.93*P.x+.37*P.y,.93*P.y-.37*P.x)/15500.', 2300))
    fine = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2550, g.uv('float2(.6*P.x-.8*P.y,.8*P.x+.6*P.y)/3900.', 2550))
    zone = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2800, g.uv('P.xy/86000.+.41', 2800))
    road = g.tex(art+'T_Field_Tracks_relay', st.SAMPLERTYPE_MASKS, 3050, g.uv('P.xy/240000.+.5', 3050))
    up = g.node(u.MaterialExpressionVertexNormalWS, -1700, 3300)
    ins = [('Crack', crack, 'RGB'), ('Fine', fine, 'RGB'), ('Zone', zone, 'B'), ('Road', road, 'R'), ('Up', up, '')]
    ice = """
float open=saturate(1.-Road*2.2)*smoothstep(.955,.995,Up.z);
float ice=smoothstep(.49,.60,Zone+.10*(Crack.b-.5))*open;
float line_=smoothstep(.93,.995,Crack.r)+.55*smoothstep(.95,1.,Fine.g);
"""
    source = base_input(g, prop.MP_BASE_COLOR)
    g.put(g.custom(ice+"""
float3 snow=Source*float3(.93,.99,1.07);
float3 deep=lerp(float3(.030,.115,.19),float3(.10,.29,.39),Crack.b)*lerp(.82,1.18,Fine.b);
float3 frozen=lerp(deep,float3(.62,.78,.86),saturate(line_)*.72);
return lerp(snow,frozen,ice*.93);
""", [('Source', source, '')]+ins, 3, 60, 2200), prop.MP_BASE_COLOR)
    rough = base_input(g, prop.MP_ROUGHNESS)
    g.put(g.custom(ice+'return lerp(Source,lerp(.13,.55,saturate(line_)),ice);',
                   [('Source', rough, '')]+ins, 1, 60, 2500), prop.MP_ROUGHNESS)
    normal = base_input(g, prop.MP_NORMAL)
    g.put(g.custom(ice+'return normalize(lerp(Source,float3(0.,0.,1.),ice*.88));',
                   [('Source', normal, '')]+ins, 3, 60, 2700), prop.MP_NORMAL)
    g.finish()


def port_ground():
    g = overlay('M_Field_Ground_port')
    pool = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2300, g.uv('float2(.93*P.x+.37*P.y,.93*P.y-.37*P.x)/9100.', 2300))
    wide = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2550, g.uv('float2(.6*P.x-.8*P.y,.8*P.x+.6*P.y)/41000.', 2550))
    road = g.tex(art+'T_Field_Tracks_port', st.SAMPLERTYPE_MASKS, 2800, g.uv('P.xy/240000.+.5', 2800))
    ins = [('P', g.pos, ''), ('Pool', pool, 'RGB'), ('Wide', wide, 'RGB'), ('Road', road, 'RGB')]
    wet = """
float damp=smoothstep(.40,.72,.62*Pool.b+.48*Wide.b+.10*Road.r);
float puddle=smoothstep(.64,.78,.66*Pool.b+.42*Wide.b);
// Four metre pours with darker joints turn the open apron into a working quay.
float2 q=float2(.0+P.x,P.y)/620.;
float2 e=abs(frac(q)-.5);
float2 w=fwidth(q)+.0035;
float2 j=smoothstep(.5-.006-w,.5-.002,e);
float joint=max(j.x,j.y)*saturate(1.2-2.*max(w.x,w.y)*8.);
"""
    source = base_input(g, prop.MP_BASE_COLOR)
    g.put(g.custom(wet+"""
float grey=dot(Source,float3(.3,.59,.11));
float3 slab=lerp(Source,grey.xxx*float3(.90,1.,1.06),.55);
// Compress the pale scan towards worn concrete without losing the painted lane marks.
slab=slab/(1.+3.2*grey)*.70;
slab=lerp(slab,Source*.8,saturate(Road.b*2.));
slab*=lerp(1.,.50,damp)*lerp(1.,.62,joint*.8*(1.-Road.r));
return lerp(slab,slab*.34+float3(.003,.006,.008),puddle);
""", [('Source', source, '')]+ins, 3, 60, 2200), prop.MP_BASE_COLOR)
    rough = base_input(g, prop.MP_ROUGHNESS)
    g.put(g.custom(wet+'return lerp(lerp(max(Source,.72),.50,damp),.07,puddle);',
                   [('Source', rough, '')]+ins, 1, 60, 2500), prop.MP_ROUGHNESS)
    normal = base_input(g, prop.MP_NORMAL)
    g.put(g.custom(wet+'return normalize(lerp(Source,float3(0.,0.,1.),max(puddle*.97,damp*.45)));',
                   [('Source', normal, '')]+ins, 3, 60, 2700), prop.MP_NORMAL)
    # The terrain slab runs 200 m past the arena. Sink that strip below the sea.
    g.put(g.custom(wet+'return lerp(.5,.22,puddle);', ins, 1, 60, 2850), prop.MP_SPECULAR)
    drop = g.custom('return float3(0.,0.,P.y<-100400. ? -2600. : 0.);', [('P', g.pos, '')], 3, 60, 2950)
    drop.set_editor_property('description', 'Shoreline drop')
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    u.SystemLibrary.execute_console_command(world, 'Circuit.BindShoreline')
    g.finish()


def cinder_ground():
    g = overlay('M_Field_Ground_cinder')
    wide = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2300, g.uv('float2(.6*P.x-.8*P.y,.8*P.x+.6*P.y)/52000.', 2300))
    ripple = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2550, g.uv('float2(.93*P.x+.37*P.y,.93*P.y-.37*P.x)/2600.', 2550))
    source = base_input(g, prop.MP_BASE_COLOR)
    g.put(g.custom("""
float sand=smoothstep(.40,.66,Wide.b);
float mud=smoothstep(.62,.36,Wide.b);
float lines=smoothstep(.90,.99,Ripple.g)*mud;
float3 c=lerp(Source,Source*float3(1.36,1.14,.86)+float3(.030,.016,.004),sand);
return c*(1.-.42*lines)*lerp(1.,.80,mud);
""", [('Source', source, ''), ('Wide', wide, 'RGB'), ('Ripple', ripple, 'RGB')], 3, 60, 2200), prop.MP_BASE_COLOR)
    # A low sun would otherwise turn open sand into a mirror.
    rough = base_input(g, prop.MP_ROUGHNESS)
    g.put(g.custom('return max(Source,.86);', [('Source', rough, '')], 1, 60, 2500), prop.MP_ROUGHNESS)
    spec = g.node(u.MaterialExpressionConstant, 60, 2700)
    spec.r = .18
    g.put(spec, prop.MP_SPECULAR)
    g.finish()


# ---------------------------------------------------------------- landmark materials

def rock_normal(g, scale=1.):
    normal = g.node(u.MaterialExpressionVertexNormalWS, -1170, -310)
    slope = g.node(u.MaterialExpressionVertexInterpolator, -850, -310)
    assert edit.connect_material_expressions(normal, '', slope, '')
    ribs = g.tex(SCREE, st.SAMPLERTYPE_MASKS, 166, g.uv(
        'float2(.68*P.x+.73*P.y+.21*P.z,.17*P.x-.13*P.y+P.z)/float2(%.0f,%.0f)' % (38800*scale, 47100*scale), 166))
    face = g.tex(SCREE, st.SAMPLERTYPE_MASKS, 712, g.uv(
        'float2(.73*P.x-.68*P.y-.31*P.z,.41*P.y+P.z)/float2(%.0f,%.0f)' % (10500*scale, 15800*scale), 712))
    g.mat.set_editor_property('tangent_space_normal', False)
    detail = g.custom("""
float3 n=normalize(Up);
float3 delta=1.25*(G.g-.5)*float3(.68,.73,.21)+.8*(F.g-.5)*float3(.73,-.68,-.31);
return normalize(n+(delta-n*dot(delta,n)));
""", [('Up', slope, ''), ('G', ribs, 'RGB'), ('F', face, 'RGB')], 3, -463, 817)
    g.put(detail, prop.MP_NORMAL)
    return slope, ribs, face


def volcano_material():
    g = Graph(SPOT+'M_Volcano')
    slope, ribs, face = rock_normal(g, 2.2)
    vertex = g.node(u.MaterialExpressionVertexColor, -1130, -530)
    timer = g.node(u.MaterialExpressionTime, -1130, -640)
    flow = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 1000, g.custom("""
float2 c=P.xy-float2(%.1f,%.1f);
float a=atan2(c.y,c.x);
return float2(a*2.2,length(c)/52000.-Clock*.0045);
""" % (VOLCANO[0]*100, VOLCANO[1]*100), [('P', g.pos, ''), ('Clock', timer, '')], 2, -1310, 1000))
    rock = g.custom("""
float pits=saturate(.5*G.b+.35*F.b+.2*G.r);
float3 c=lerp(float3(.010,.008,.009),float3(.048,.034,.032),pits*pits*1.4);
return c*lerp(.45,1.2,V.g);
""", [('G', ribs, 'RGB'), ('F', face, 'RGB'), ('V', vertex, '')], 3, -365, -284)
    g.put(rock, prop.MP_BASE_COLOR)
    g.put(g.custom("""
float stream=smoothstep(.40,.80,V.b+.36*(L.r-.55));
float core=smoothstep(.62,1.,V.b+.30*(L.r-.5));
float3 e=lerp(float3(2.1,.17,.010),float3(11.,3.1,.34),core)*stream*(.55+.75*L.b);
e+=float3(.62,.060,.006)*smoothstep(.05,.65,V.b);
// Crater light catches the upper ridges.
e+=float3(.42,.055,.010)*pow(V.r,6.)*(.4+G.r);
return e+A*float3(.05,.022,.028);
""", [('V', vertex, ''), ('L', flow, 'RGB'), ('G', ribs, 'RGB'), ('A', rock, '')], 3, -134, 128), prop.MP_EMISSIVE_COLOR)
    rough = g.node(u.MaterialExpressionConstant, -241, 384)
    rough.r = .92
    g.put(rough, prop.MP_ROUGHNESS)
    g.finish()
    return g.mat


def lava_cliffs():
    """Pour falls down the inner faces of the caldera wall through its existing ridge material."""
    g = object.__new__(Graph)
    g.mat = asset(SPOT+'M_Escarpment_Cinder')
    g.pos = g.node(u.MaterialExpressionWorldPosition, -1890, 2230)
    timer = g.node(u.MaterialExpressionTime, -1700, 2100)
    flow = g.tex(FISSURES, st.SAMPLERTYPE_MASKS, 2300, g.custom("""
float a=atan2(P.y,P.x);
return float2(a*7.,length(P)/9500.+Clock*.02);
""", [('P', g.pos, ''), ('Clock', timer, '')], 2, -1310, 2300))
    base = base_input(g, prop.MP_BASE_COLOR)
    fill = base_input(g, prop.MP_EMISSIVE_COLOR)
    g.put(g.custom("""
float grey=dot(Source,float3(.3,.59,.11));
return lerp(grey.xxx*float3(1.02,.90,.90),Source,.25)*.30;
""", [('Source', base, '')], 3, 60, 2000), prop.MP_BASE_COLOR)
    g.put(g.custom("""
float a=atan2(P.y,P.x);
float r=length(P.xy)*.01;
float glow=0.,heat=0.;
// Azimuth, half width in metres and how far up each fall starts.
const float3 falls[7]={float3(-2.34,9.,.9),float3(-1.23,13.,1.),float3(-.52,7.,.7),float3(.44,10.,.9),float3(1.31,8.,.8),float3(2.18,12.,1.),float3(2.92,7.,.7)};
for(int i=0;i<7;++i){
    float drift=.016*sin(r*.021+i*2.1)+.007*sin(r*.067+i);
    float off=abs(atan2(sin(a-falls[i].x-drift),cos(a-falls[i].x-drift)))*r;
    float w=falls[i].y*(1.+.45*(L.b-.5))*lerp(1.9,.65,saturate(P.z*.01/190.));
    float body=1.-smoothstep(w*.55,w,off);
    float top=1.-smoothstep(150.*falls[i].z,215.*falls[i].z,P.z*.01);
    heat=max(heat,body*top);
    glow=max(glow,exp(-off/(w*2.6))*top);
}
heat*=step(r,1560.);
glow*=step(r,1700.);
float3 lava=lerp(float3(2.4,.22,.012),float3(10.,2.7,.28),smoothstep(.42,.9,L.r));
return Fill*float3(.36,.17,.19)+lava*heat+float3(.42,.045,.005)*glow;
""", [('P', g.pos, ''), ('L', flow, 'RGB'), ('Fill', fill, '')], 3, 60, 2500), prop.MP_EMISSIVE_COLOR)
    g.finish()


def mesa_material():
    g = Graph(SPOT+'M_Mesa')
    slope, ribs, face = rock_normal(g, 1.3)
    vertex = g.node(u.MaterialExpressionVertexColor, -1130, -530)
    rock = g.custom("""
float steep=1.-abs(normalize(Up).z);
float z=P.z*.01+4.*(G.r-.5)+.012*P.x*.01;
float bed=.5+.5*sin(z*.41+2.*sin(z*.093));
float thin=.5+.5*sin(z*1.9+3.*G.b);
float3 red=lerp(float3(.30,.095,.040),float3(.52,.215,.092),bed);
red*=lerp(.80,1.12,thin)*lerp(.62,1.28,F.r*.6+G.b*.5);
float3 talus=float3(.34,.15,.070)*lerp(.7,1.2,G.r);
float3 c=lerp(talus,red,smoothstep(.22,.55,steep));
return c*lerp(.42,1.12,V.g);
""", [('Up', slope, ''), ('P', g.pos, ''), ('G', ribs, 'RGB'), ('F', face, 'RGB'), ('V', vertex, '')], 3, -365, -284)
    g.put(rock, prop.MP_BASE_COLOR)
    g.put(g.custom('return A*float3(.17,.15,.19);', [('A', rock, '')], 3, -134, 128), prop.MP_EMISSIVE_COLOR)
    rough = g.node(u.MaterialExpressionConstant, -241, 384)
    rough.r = .94
    g.put(rough, prop.MP_ROUGHNESS)
    g.finish()
    return g.mat


def sea_material():
    g = Graph(art+'M_Field_HarborWater')
    look = LOOK['TidebreakPort']
    timer = g.node(u.MaterialExpressionTime, -1890, 300)
    layers = []
    for n, (size, vx, vy) in enumerate(((2300, .031, .017), (7900, -.012, .016), (31000, .004, .006))):
        layers.append(g.tex(FISSURES, st.SAMPLERTYPE_MASKS, n*260, g.custom(
            'return float2(%.2f*P.x+%.2f*P.y,%.2f*P.y-%.2f*P.x)/%d.+float2(%.4f,%.4f)*Clock;'
            % (cos(n*1.1), sin(n*1.1), cos(n*1.1), sin(n*1.1), size, vx, vy),
            [('P', g.pos, ''), ('Clock', timer, '')], 2, -1310, n*260)))
    g.mat.set_editor_property('tangent_space_normal', False)
    height = g.custom('return A*46.+B*150.+C*260.;', [('A', layers[0], 'A'), ('B', layers[1], 'A'), ('C', layers[2], 'A')], 1, -620, 0)
    normal = g.custom("""
float3 dx=ddx(P),dy=ddy(P);
float hx=ddx(H),hy=ddy(H);
float det=dx.x*dy.y-dx.y*dy.x;
float2 slope=abs(det)>1e-6?float2(hx*dy.y-hy*dx.y,hy*dx.x-hx*dy.x)/det:0.;
float far=length(P-Eye);
slope*=1./(1.+far/46000.);
return normalize(float3(-clamp(slope,-.55,.55),1.));
""", [('P', g.pos, ''), ('H', height, ''), ('Eye', g.node(u.MaterialExpressionCameraPositionWS, -900, 420), '')], 3, -420, 330)
    g.put(normal, prop.MP_NORMAL)
    foam = g.custom("""
float crest=smoothstep(.70,.88,B*.62+C*.44)*smoothstep(.42,.74,A);
float shore=exp(-abs(P.y*.01-(%.1f))/7.)*smoothstep(.30,.62,A);
return saturate(crest*.75+shore);
""" % (QUAY-46.), [('P', g.pos, ''), ('A', layers[0], 'B'), ('B', layers[1], 'A'), ('C', layers[2], 'A')], 1, -620, 560)
    g.put(g.custom('return lerp(float3(.008,.026,.032),float3(.44,.50,.51),F);', [('F', foam, '')], 3, -200, -100), prop.MP_BASE_COLOR)
    g.put(g.custom('return lerp(.11,.72,F);', [('F', foam, '')], 1, -200, 80), prop.MP_ROUGHNESS)
    spec = g.node(u.MaterialExpressionConstant, -200, 180)
    spec.r = .22
    g.put(spec, prop.MP_SPECULAR)
    # Low settings have no screen reflections, so carry the sky's own tone in the surface.
    ray = g.node(u.MaterialExpressionCameraVectorWS, -900, 760)
    g.put(g.custom("""
float f=pow(1.-saturate(dot(normalize(Ray),N)),4.);
return lerp(float3(.004,.020,.025),SKY,f*.26);
""".replace('SKY', triple(look['mid'])), [('Ray', ray, ''), ('N', normal, '')], 3, -200, 520), prop.MP_EMISSIVE_COLOR)
    g.finish()
    return g.mat


def harbour_material():
    """Vertex paint with rust runs, corrugation-scale dirt and lamps where the paint is bright."""
    g = Graph(SPOT+'M_HarbourPaint')
    vertex = g.node(u.MaterialExpressionVertexColor, -1130, -530)
    grime = g.tex(art+'T_MountainGrain', st.SAMPLERTYPE_LINEAR_COLOR, 0, g.uv('float2(P.x+.7*P.y,P.z*.33)/1900.', 0))
    lamp = 'float lamp=step(1.01,max(V.r,max(V.g,V.b)))*0.+step(.985,V.r)*step(.80,V.g);'
    g.put(g.custom(lamp+'return lerp(V*lerp(.52,1.12,G.r)*lerp(float3(1.,.86,.75),float3(1.,1.,1.),smoothstep(.22,.5,G.g)),.02,lamp);',
                   [('V', vertex, ''), ('G', grime, 'RGB')], 3, -365, -284), prop.MP_BASE_COLOR)
    g.put(g.custom('return .38+.40*G;', [('G', grime, 'G')], 1, -365, 0), prop.MP_ROUGHNESS)
    g.put(g.custom(lamp+'return lamp*float3(26.,15.,5.5)+V*(1.-lamp)*.022;', [('V', vertex, '')], 3, -365, 200), prop.MP_EMISSIVE_COLOR)
    g.finish()
    return g.mat


# ---------------------------------------------------------------- landmark meshes (centimetres)

def volcano():
    rng = Random(2614)
    cols, rows = 480, 96
    waves = [[rng.uniform(-1, 1) for _ in range(n)] for n in (7, 17, 43, 97, 210)]

    def ring(k, s):
        v = waves[k]
        x = (s % 1.)*len(v)
        i = int(x)
        t = x-i
        return v[i % len(v)]+(v[(i+1) % len(v)]-v[i % len(v)])*t*t*(3-2*t)

    base, crater, top = 3100., 225., VOLCANO[2]
    streams = [(rng.random(), rng.uniform(17, 36), rng.uniform(.35, 1.)) for _ in range(17)]
    m = kit.Batch()
    for j in range(rows+1):
        t = j/rows
        for i in range(cols):
            f = i/cols
            a = f*tau
            if t < .07:
                q = t/.07
                r = crater*q
                z = top-150.+150.*smooth(q)
                shelter, hot = .5, 1.-smooth((q-.35)/.55)
            else:
                s = (t-.07)/.93
                r = crater+(base-crater)*s**1.25
                w = f+.004*sin(9*a+7*s)+.002*sin(23*a-9*s)
                rib = .50*ring(1, w)+.34*ring(2, w)+.22*ring(3, w)+.12*ring(4, w)
                z = top*(1.-s)**2.05*(1.+.05*ring(0, f)*sin(pi*s))
                cut = smooth(s/.07)*(1.-smooth((s-.72)/.28))
                z += rib*cut*(26.+128.*s*(1.-s)*2.)
                z += 34.*ring(1, f)*(1.-smooth(s/.10))
                z -= 60.*smooth((s-.85)/.15)
                shelter = .60+.42*rib
                hot = 1.-smooth(s/.030)
                for home, width, length in streams:
                    path = home+.012*sin(6.*s+home*50)+.005*sin(23.*s+home*90)
                    off = abs((f-path+.5) % 1.-.5)*tau*r
                    span = width*(1.+1.3*s)
                    hot = max(hot, smooth(1.35-off/span)*(1.-smooth((s-.50*length)/.16)))
            m.points.append(((VOLCANO[0]+r*cos(a))*100, (VOLCANO[1]+r*sin(a))*100, z*100))
            m.colors.append((min(1., max(0., z/top)), min(1., max(0., shelter)), hot, 1.))
            m.uv.append((f, t))
            if j:
                p, q = (j-1)*cols+i, (j-1)*cols+(i+1) % cols
                m.triangles.extend(((p, q, p+cols), (q, q+cols, p+cols)))
    return m


def mesas():
    rng = Random(88)
    m = kit.Batch()
    # Azimuth in degrees, distance, radius and height in metres.
    sites = [(-104, 1290, 150, 285), (-88, 1470, 215, 385), (-118, 1560, 95, 330), (-61, 1380, 120, 245), (-20, 1420, 190, 330),
             (-6, 1300, 62, 268), (31, 1500, 235, 360), (52, 1330, 80, 300), (57, 1395, 52, 255), (96, 1450, 200, 345),
             (133, 1360, 130, 270), (141, 1490, 78, 340), (171, 1440, 225, 365), (-151, 1370, 105, 290), (-144, 1520, 175, 350)]
    for az, dist, rad, tall in sites:
        a0 = radians(az)
        dist *= max(1., 1./max(abs(cos(a0)), abs(sin(a0)))*.93)
        cx, cy = dist*cos(a0), dist*sin(a0)
        waves = [[rng.uniform(-1, 1) for _ in range(n)] for n in (5, 11, 26, 59)]
        squash, turn = rng.uniform(.55, .95), rng.uniform(0, pi)
        cols = 128
        # Radius and height of each contour: talus apron, stepped cliffs, a broken cap.
        profile = [(2.3, -40), (1.95, 12), (1.6, .13*tall), (1.34, .26*tall), (1.20, .33*tall), (1.10, .35*tall),
                   (1.06, .50*tall), (1.035, .60*tall), (.985, .615*tall), (.955, .76*tall), (.93, .90*tall),
                   (.90, .955*tall), (.84, .985*tall), (.60, 1.0*tall), (.25, 1.015*tall), (0., 1.02*tall)]
        start = len(m.points)
        for j, (k, z) in enumerate(profile):
            for i in range(cols):
                f = i/cols
                a = f*tau
                n = 0.
                for v, amp in zip(waves, (.20, .13, .085, .045)):
                    x = f*len(v)
                    q = int(x)
                    t = x-q
                    n += amp*(v[q]+(v[(q+1) % len(v)]-v[q])*t*t*(3-2*t))
                r = rad*k*(1.+n*(1. if j > 3 else .8))
                x, y = r*cos(a), r*sin(a)*squash
                zz = z+(13.*sin(a*3+rad)+9.*sin(a*7))*(1. if 10 <= j < 15 else 0.)
                m.points.append(((cx+x*cos(turn)-y*sin(turn))*100, (cy+x*sin(turn)+y*cos(turn))*100, zz*100))
                m.colors.append((z/tall if z > 0 else 0., min(1., max(0., .66+1.6*n)), 0., 1.))
                m.uv.append((f, j/len(profile)))
                if j:
                    p, q = start+(j-1)*cols+i, start+(j-1)*cols+(i+1) % cols
                    m.triangles.extend(((p, q, p+cols), (q, q+cols, p+cols)))
    # Freestanding arches between the arena wall and the mesas.
    for az, dist, width, tall, yaw in ((-92, 1105, 118, 128, 4), (14, 1120, 96, 104, 95), (118, 1130, 132, 142, 212), (-167, 1115, 88, 98, 97)):
        a0 = radians(az)
        dist *= max(1., 1./max(abs(cos(a0)), abs(sin(a0)))*.98)
        cx, cy, yaw = dist*cos(a0), dist*sin(a0), radians(yaw)
        waves = [[rng.uniform(-1, 1) for _ in range(23)] for _ in range(9)]
        steps, sides = 72, 28
        start = len(m.points)
        for j in range(steps+1):
            t = j/steps
            along = pi*t
            px, pz = -width*cos(along), tall*1.45*max(0., sin(along))**.62-30.*(1.-sin(along))
            thick = 13.+19.*abs(cos(along))**3+3.*sin(9*t)+2.*sin(23*t)
            nx, nz = -cos(along), .25+sin(along)
            size = hypot(nx, nz)
            for i in range(sides):
                b = tau*i/sides
                w = waves[int(t*8.99)]
                k = thick*(1.+.20*w[int(i/sides*23)]*.7+.12*sin(3*b+7*t)+.07*sin(9*b-13*t))
                ox, oy = k*cos(b), k*.95*sin(b)
                x, z = px+ox*nx/size, pz+ox*nz/size
                m.points.append(((cx+x*cos(yaw)-oy*sin(yaw))*100, (cy+x*sin(yaw)+oy*cos(yaw))*100, z*100))
                m.colors.append((.5, .62+.2*sin(3*b+7*t)-(.24 if cos(b) < -.4 else 0.), 0., 1.))
                m.uv.append((t, i/sides))
                if j:
                    p, q = start+(j-1)*sides+i, start+(j-1)*sides+(i+1) % sides
                    m.triangles.extend(((p, q, p+sides), (q, q+sides, p+sides)))
    return m


LAMP = (1., .84, .5)
BOXES = [(.31, .045, .032), (.022, .15, .16), (.045, .10, .21), (.42, .16, .030), (.17, .19, .18), (.055, .15, .075), (.36, .33, .26)]


def metre_box(m, x, y, z, sx, sy, sz, color, yaw=0.):
    m.box((x*100, y*100, z*100), (sx*100, sy*100, sz*100), color, yaw)


def beam(m, a, b, size, color):
    """A square strut between two points in metres."""
    d = [q-p for p, q in zip(a, b)]
    length = hypot(*d)
    f = [v/length for v in d]
    side = [-f[1], f[0], 0.] if hypot(f[0], f[1]) > .01 else [1., 0., 0.]
    k = hypot(*side)
    side = [v/k for v in side]
    up = [f[1]*side[2]-f[2]*side[1], f[2]*side[0]-f[0]*side[2], f[0]*side[1]-f[1]*side[0]]
    h = size*50.

    def corner(p, i, j):
        return tuple(p[n]*100+side[n]*i*h+up[n]*j*h for n in range(3))
    ring = ((-1, -1), (1, -1), (1, 1), (-1, 1))
    for n in range(4):
        i, j = ring[n], ring[(n+1) % 4]
        m.quad(corner(a, *i), corner(a, *j), corner(b, *j), corner(b, *i), color)
    m.quad(*[corner(a, *c) for c in reversed(ring)], color)
    m.quad(*[corner(b, *c) for c in ring], color)


def quay(edge):
    """The sea wall, an apron for the cranes and a kerb that follows the terrain edge."""
    m = kit.Batch()
    for n in range(-100, 100, 10):
        x = n*10+50.
        z = max(edge(x-50), edge(x), edge(x+50))/100.
        metre_box(m, x, QUAY-24., z-13.9, 100., 46., 28., (.15, .165, .165))
        metre_box(m, x, QUAY-46.4, z-7., 100., 1.4, 14.4, (.052, .058, .06))
        for k in range(25):
            metre_box(m, x-48+k*4, QUAY-.6, z+.42, 4., 1., .85, (.62, .38, .025) if k % 2 else (.025, .027, .028))
        for k in range(5):
            metre_box(m, x-40+k*20, QUAY-46., z+.75, 1.1, 1.1, 1.3, (.62, .34, .02))
            metre_box(m, x-40+k*20, QUAY-46., z+1.5, 1.7, 1.7, .4, (.62, .34, .02))
        for rail in (-9., -40.):
            metre_box(m, x, QUAY+rail, z+.12, 100., .35, .12, (.10, .085, .075))
    return m


def quay_crane():
    m = kit.Batch()
    orange, dark, white = (.66, .16, .022), (.055, .06, .065), (.62, .62, .56)
    for x in (-13., 13.):
        for y in (15.5, -15.5):
            beam(m, (x, y, 0), (x, y, 47), 2.1, orange)
            metre_box(m, x, y, 1.1, 7.6, 2.5, 2.2, dark)
        for z in (14.5, 46):
            beam(m, (x, 15.5, z), (x, -15.5, z), 1.9, orange)
        beam(m, (x, 15.5, 15), (x, -15.5, 45), 1., orange)
        beam(m, (x, 15.5, 45), (x*.35, -3., 74), 1.1, orange)
        beam(m, (x, -15.5, 46), (x*.35, -3., 74), 1.3, orange)
    for y in (15.5, -15.5):
        for z in (14.5, 46):
            beam(m, (-13, y, z), (13, y, z), 1.7, orange)
        beam(m, (-13, y, 46), (0, y, 30), .8, orange)
        beam(m, (13, y, 46), (0, y, 30), .8, orange)
    for x in (-4., 4.):
        beam(m, (x, 38, 48), (x, -76, 48), 1.5, orange)
        beam(m, (x, 38, 51.5), (x, -76, 51.5), .7, orange)
        for k in range(19):
            y = 36-k*6
            beam(m, (x, y, 48), (x, y-3, 51.5), .42, orange)
            beam(m, (x, y-3, 51.5), (x, y-6, 48), .42, orange)
        beam(m, (x*.4, -3, 74), (x, -68, 51.5), .55, orange)
        beam(m, (x*.4, -3, 74), (x, -36, 51.5), .55, orange)
        beam(m, (x*.4, -3, 74), (x, 33, 51.5), .55, orange)
    for k in range(10):
        beam(m, (-4, 36-k*12, 48), (4, 36-k*12, 48), .7, orange)
    metre_box(m, 0, 27, 54, 8.5, 15, 6, white)
    metre_box(m, 0, -27, 45, 6.5, 6, 3., white)
    metre_box(m, 0, -27, 25.5, 2.5, 12.2, .8, SAFE)
    for x in (-2, 2):
        for y in (-31, -23):
            beam(m, (x, y, 44), (x*.5, y, 26), .14, dark)
    metre_box(m, 0, -27, 23.6, 2.45, 12.2, 2.6, BOXES[1])
    for x, y, z in ((-13, 16.8, 14), (13, 16.8, 14), (-13, 16.8, 45), (13, 16.8, 45), (0, 37.6, 49), (-4.6, -20, 47.2), (4.6, -50, 47.2), (0, -3, 75.3), (0, -76.5, 49)):
        metre_box(m, x, y, z, 1.5, 1.1, 1., LAMP)
    return m


SAFE = (.62, .36, .025)


def container_ship(seed, tiers):
    rng = Random(seed)
    m = kit.Batch()
    length, beam_w = 236., 34.
    hull, boot, deck = (.030, .052, .072), (.21, .030, .024), (.10, .045, .032)

    def section(t):
        """Half width and keel offset from stern (0) to bow (1)."""
        full = 1.-smooth((t-.74)/.26)**1.5
        stern = .80+.20*smooth(t/.12)
        return max(.02, full*stern)
    steps = 44
    levels = [(-6., .80, boot), (0., .93, boot), (2.2, .96, hull), (17., 1., hull), (18.6, 1.01, hull)]
    prev = None
    for n in range(steps+1):
        t = n/steps
        w = section(t)*beam_w/2
        flare = smooth((t-.72)/.28)
        rise = 6.*smooth((t-.86)/.14)
        x = (t-.5)*length
        rows = [(x+flare*(z+6)*.62, w*(k+(1-k)*(1-flare)*.5)+flare*(z+6)*.055, z+(rise if z > 10 else 0.)) for z, k, _ in levels]
        if prev:
            for i in range(len(levels)-1):
                for s in (1, -1):
                    p = [(prev[i][0], s*prev[i][1]), (rows[i][0], s*rows[i][1]), (rows[i+1][0], s*rows[i+1][1]), (prev[i+1][0], s*prev[i+1][1])]
                    z = [prev[i][2], rows[i][2], rows[i+1][2], prev[i+1][2]]
                    q = [(a*100, b*100, c*100) for (a, b), c in zip(p, z)]
                    m.quad(*(q[::-1] if s > 0 else q), levels[i+1][2])
            a, b = prev[-2], rows[-2]
            m.quad((a[0]*100, -a[1]*100, a[2]*100), (b[0]*100, -b[1]*100, b[2]*100), (b[0]*100, b[1]*100, b[2]*100), (a[0]*100, a[1]*100, a[2]*100), deck)
        else:
            for i in range(len(levels)-1):
                a, b = rows[i], rows[i+1]
                m.quad((a[0]*100, a[1]*100, a[2]*100), (a[0]*100, -a[1]*100, a[2]*100), (b[0]*100, -b[1]*100, b[2]*100), (b[0]*100, b[1]*100, b[2]*100), levels[i+1][2])
        prev = rows
    # Bridge and funnel aft of the last bays.
    white = (.60, .62, .58)
    metre_box(m, -78, 0, 30, 14, 31, 26, white)
    metre_box(m, -78, 0, 45, 11, 38, 4.5, white)
    metre_box(m, -78, 0, 45.4, 11.4, 33, 1.6, (.018, .025, .03))
    metre_box(m, -96, 0, 33, 12, 13, 30, (.035, .055, .08))
    metre_box(m, -96, 0, 46, 12.3, 13.3, 3, (.55, .14, .02))
    beam(m, (-78, 0, 47), (-78, 0, 62), 1., white)
    for level in range(5):
        for k in range(9):
            if rng.random() < .55:
                metre_box(m, -70.9, -13.6+k*3.4, 21+level*4.4, .3, 1.5, 1.1, LAMP)
                metre_box(m, -78+rng.uniform(-5, 5), 15.6, 21+level*4.4, 1.5, .3, 1.1, LAMP)
    for x, y, z in ((-78, 0, 62.5), (100, 0, 33), (-72, 18.5, 47.6), (-72, -18.5, 47.6)):
        metre_box(m, x, y, z, 1.3, 1.3, 1.2, LAMP)
    beam(m, (104, 0, 20), (104, 0, 32), 1., white)
    for bay in [-111]+list(range(-62, 88, 13)):
        room = int(section((bay+6)/length+.5)*beam_w/2.62)-1
        for row in range(room):
            stack = max(1, tiers-rng.choice((0, 0, 0, 1, 1, 2, 3)))
            for t in range(stack):
                c = rng.choice(BOXES)
                k = rng.uniform(.75, 1.15)
                metre_box(m, bay+6, (row-(room-1)/2)*2.56, 19.6+t*2.68, 12.1, 2.42, 2.56, tuple(v*k for v in c))
    return m


def breakwater():
    """A rubble mole with a lighthouse, far enough out to give the bay a middle distance."""
    rng = Random(41)
    m = kit.Batch()
    for n in range(260):
        x = -1500+n*5.4+rng.uniform(-2, 2)
        y = -1820-150*sin((x+1500)/1400*pi)+rng.uniform(-7, 7)
        s = rng.uniform(5, 11)
        metre_box(m, x, y, SEA+rng.uniform(0, 2.4), s, s*rng.uniform(.6, 1.1), rng.uniform(4, 8), tuple(rng.uniform(.045, .10) for _ in range(1))*3, rng.uniform(0, 3))
    x, y = -92., -1828.
    m.tube(x*100, y*100, -600, 1100, 1700, (.17, .18, .17), 20)
    for k in range(6):
        m.tube(x*100, y*100, 500+k*620, 620, 460-k*32, (.52, .055, .035) if k % 2 else (.62, .60, .54), 18)
    m.tube(x*100, y*100, 4220, 60, 420, (.05, .05, .05), 18)
    m.tube(x*100, y*100, 4280, 300, 190, LAMP, 12)
    m.tube(x*100, y*100, 4580, 130, 240, (.45, .05, .03), 12)
    return m


def coast(distant):
    """The shared mountain shells with their seaward third drowned below the water line."""
    batch = skyline.terrain(distant)
    turn = 71. if distant else 0.
    points = []
    for x, y, z in batch.points:
        bearing = atan2(y, x)+radians(turn)
        sea = -sin(bearing)
        keep = 1.-smooth((sea-(.26 if distant else .34))/.26)
        points.append((x, y, (z+6500.)*keep-6500.-(1.-keep)*9000.))
    batch.points = points
    return batch


def sea_plane():
    m = kit.Batch()
    for x in range(-12, 12):
        for y in range(-13, 0):
            a, b, c, d = x*1000., y*1000.+QUAY+45., (x+1)*1000., (y+1)*1000.+QUAY+45.
            m.quad((a*100, b*100, SEA*100), (c*100, b*100, SEA*100), (c*100, d*100, SEA*100), (a*100, d*100, SEA*100), (1., 1., 1.))
    return m


# ---------------------------------------------------------------- levels

def put(mesh, label, mat, x=0., y=0., z=0., yaw=0., scale=1., shadow=False):
    a = kit.ACTORS.spawn_actor_from_class(u.StaticMeshActor, u.Vector(x*100, y*100, z*100), u.Rotator(yaw=yaw))
    a.tags = [TAG]
    a.set_actor_label('Spectacle | '+label)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    c.set_material(0, mat)
    c.set_collision_profile_name('NoCollision')
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(shadow)
    a.set_actor_scale3d(u.Vector(scale, scale, scale))
    return a


def probe(key):
    name = 'SkyLight26_'+SUFFIX[key]
    task = u.AssetImportTask()
    task.filename = str(project/'Saved'/(name+'.hdr'))
    task.destination_path = art.rstrip('/')
    task.automated = task.save = True
    task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    cube = asset(art+name)
    assert isinstance(cube, u.TextureCube), name
    return cube


def light(key, sky):
    look = LOOK[key]
    found = []
    for a in kit.ACTORS.get_all_level_actors():
        if isinstance(a, u.DirectionalLight):
            found.append('sun')
            c = a.light_component
            c.modify()
            for name, val in dict(temperature=float(look['temp']), intensity=look['sun'], light_source_angle=1.3).items():
                c.set_editor_property(name, val)
            a.set_actor_rotation(u.Rotator(roll=0, pitch=-look['angle'], yaw=look['yaw']), False)
        elif isinstance(a, u.SkyLight):
            found.append('fill')
            c = a.light_component
            c.modify()
            c.set_editor_property('intensity', look['fill'])
            c.set_light_color(u.LinearColor(*look['tint'], 1.))
            c.set_editor_property('cubemap', probe(key))
        elif isinstance(a, u.ExponentialHeightFog):
            found.append('fog')
            c = a.get_component_by_class(u.ExponentialHeightFogComponent)
            c.modify()
            for name, val in dict(fog_density=look['haze'], fog_max_opacity=look['limit'],
                                  fog_inscattering_luminance=u.LinearColor(*look['air'], 1.)).items():
                c.set_editor_property(name, val)
        elif isinstance(a, u.PostProcessVolume) and a.actor_has_tag('DistrictAtmosphere'):
            found.append('film')
            a.modify()
            post = a.get_editor_property('settings')
            for k, v in dict(auto_exposure_bias=look['exposure'], color_saturation=u.Vector4(1., 1., 1., look['sat']),
                             color_contrast=u.Vector4(1., 1., 1., look['contrast']), bloom_intensity=.42).items():
                post.set_editor_property('override_'+k, True)
                post.set_editor_property(k, v)
            a.set_editor_property('settings', post)
        elif isinstance(a, u.StaticMeshActor):
            c = a.static_mesh_component
            if c.static_mesh and c.static_mesh.get_name() == 'SM_DesertSky':
                found.append('sky')
                c.modify()
                c.set_material(0, sky)
    assert sorted(found) == ['fill', 'film', 'fog', 'sky', 'sun'], (key, found)


def level(key):
    assert kit.LEVELS.load_level(MAPS+key)
    for a in kit.ACTORS.get_all_level_actors():
        if a.actor_has_tag(TAG):
            kit.ACTORS.destroy_actor(a)
    light(key, SKIES[key])
    if key == 'EmberCaldera':
        put(MESHES['Volcano'], 'Volcano', MATS['volcano'])
    elif key == 'CinderBasin':
        put(MESHES['Mesas'], 'Mesas', MATS['mesa'])
    elif key == 'TidebreakPort':
        shells = {'SM_TalusBelt': 'CoastBelt', 'SM_Watershed': 'CoastWatershed', 'SM_CoastBelt': 'CoastBelt', 'SM_CoastWatershed': 'CoastWatershed'}
        swapped = 0
        for a in kit.ACTORS.get_all_level_actors():
            if not isinstance(a, u.StaticMeshActor) or not a.static_mesh_component.static_mesh:
                continue
            c = a.static_mesh_component
            name = c.static_mesh.get_name()
            if name in shells:
                paint = c.get_material(0)
                c.modify()
                c.set_static_mesh(MESHES[shells[name]])
                c.set_material(0, paint)
                swapped += 1
            elif name == 'SM_HarborWater':
                c.modify()
                c.set_visibility(False)
                c.set_hidden_in_game(True)
        assert swapped == 2, swapped
        paint = MATS['harbour']
        put(MESHES['OpenSea'], 'Open sea', MATS['sea'])
        put(MESHES['Quay'], 'Quay wall', paint)
        for n, x in enumerate((-820, -640, -330, -190, 60, 330, 470, 760)):
            put(MESHES['QuayCrane'], 'Quay crane %d' % (n+1), paint, x, QUAY-24.5, EDGE(x)/100., 0., 1., True)
        put(MESHES['ShipLaden'], 'Laden ship', paint, -250, QUAY-66., SEA+1.)
        put(MESHES['ShipHalf'], 'Half worked ship', paint, 400, QUAY-66., SEA+3., 180.)
        put(MESHES['ShipLaden'], 'Ship under way', paint, 860, -2350, SEA, 196.)
        put(MESHES['ShipHalf'], 'Ship at anchor', paint, -1500, -3300, SEA, 24.)
        put(MESHES['Breakwater'], 'Breakwater', paint)
    assert kit.LEVELS.save_current_level()
    u.log_warning('SPECTACLE_READY '+key)


def terrain_edge():
    """Highest ground along the harbour side, read from the drivable mesh."""
    assert kit.LEVELS.load_level(MAPS+'TidebreakPort')
    import json
    data = json.loads((project/'Saved/Authoring/districts/port.json').read_text())['surface']
    n = 241

    def height(x, y):
        fx, fy = (x+1200)/10, (y+1200)/10
        i, j = max(0, min(n-2, int(fx))), max(0, min(n-2, int(fy)))
        return max(data[j*n+i], data[j*n+i+1], data[(j+1)*n+i], data[(j+1)*n+i+1])
    return lambda x: max(height(x, QUAY+1.), height(x, QUAY-1.))


if __name__ == '__main__':
    only = os.environ.get('DUST_SPECTACLE', '').split()
    keys = [k for k in LOOK if not only or k in only]
    data_texture(FISSURES)
    # Rebuild the scan, road and weather layers first so this pass never stacks on itself.
    specs = {'cinder': ("cinder", "float3(1.03,.82,.63)", "float3(.189,.104,.054)", .57, .65),
             'relay': ("relay", "float3(.96,1.,1.05)", "float3(.245,.316,.37)", .38, .29),
             'port': ("port", "float3(.72,.78,.84)", "float3(.057,.063,.069)", .47, .56),
             'caldera': ("caldera", "float3(.72,.57,.52)", "float3(.132,.081,.06)", .65, .68)}
    finish = {'cinder': cinder_ground, 'relay': relay_ground, 'port': port_ground, 'caldera': caldera_ground}
    for k in keys:
        s = SUFFIX[k]
        ground.surface(*specs[s])
        surface_layer(art+'M_Field_Ground_'+s)
        finish[s]()
    SKIES = {k: dome(k) for k in keys}
    MATS, MESHES = {}, {}
    if 'EmberCaldera' in keys:
        from author_visual23 import escarpment
        escarpment('Cinder')
        lava_cliffs()
        MATS['volcano'] = volcano_material()
        MESHES['Volcano'] = bake_mesh(volcano(), 'Volcano', MATS['volcano'])
    if 'CinderBasin' in keys:
        MATS['mesa'] = mesa_material()
        MESHES['Mesas'] = bake_mesh(mesas(), 'Mesas', MATS['mesa'])
    if 'TidebreakPort' in keys:
        MATS['sea'], MATS['harbour'] = sea_material(), harbour_material()
        EDGE = terrain_edge()
        ridge = asset(SPOT+'M_Escarpment_Coastal')
        for name, build, mat in (('CoastBelt', lambda: coast(False), ridge), ('CoastWatershed', lambda: coast(True), ridge),
                                 ('OpenSea', sea_plane, MATS['sea']), ('Quay', lambda: quay(EDGE), MATS['harbour']),
                                 ('QuayCrane', quay_crane, MATS['harbour']), ('ShipLaden', lambda: container_ship(7, 6), MATS['harbour']),
                                 ('ShipHalf', lambda: container_ship(19, 3), MATS['harbour']), ('Breakwater', breakwater, MATS['harbour'])):
            MESHES[name] = bake_mesh(build(), name, mat)
    for k in keys:
        level(k)
    u.log_warning('SPECTACLE26_COMPLETE')
