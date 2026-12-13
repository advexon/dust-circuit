"""UE 5.5. Layer worn coatings, mineral variation and rain-dark asphalt over the district meshes."""
import sys
from pathlib import Path
import unreal as u
project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0,str(project/'Tools/Production'))
from author_world_finish import Graph,art,edit,st,prop,install

depot='/Game/DustCircuit/Depot/'
grain=art+'T_MountainGrain'

def surface_space(g):
    pos=g.node(u.MaterialExpressionTransformPosition,-1360,-720)
    pos.set_editor_property('transform_source_type',u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    pos.set_editor_property('transform_type',u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    assert edit.connect_material_expressions(g.pos,'',pos,'')
    return pos

def asphalt():
    g=Graph(depot+'M_MaintenanceApron')
    mark=g.tex(depot+'T_BayMask',st.SAMPLERTYPE_MASKS,-640)
    uv=g.uv('P.xy/327.',-327)
    base=g.tex(depot+'T_worn_asphalt_Diffuse',st.SAMPLERTYPE_COLOR,-330,uv)
    orm=g.tex(depot+'T_worn_asphalt_arm',st.SAMPLERTYPE_MASKS,-30,uv)
    grit=g.tex(art+'T_port_normal',st.SAMPLERTYPE_NORMAL,242,g.uv('P.xy/384.',245))
    macro=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,551,g.uv('float2(P.y,-P.x)/1670.',549))
    ins=[('A',base,'RGB'),('M',mark,'R'),('H',macro,'RGB'),('R',orm,'G')]
    g.put(g.custom("""
float pool=smoothstep(.51,.78,H.g+.12*(R-.5));
float stain=saturate(.34+.92*H.r-.36*pool+.29*R);
float3 road=A*float3(1.03,1.03,1.0)*lerp(.44,1.26,stain);
float3 broken=lerp(road,float3(.49,.405,.245),M*saturate(.46+.45*R+.18*H.r));
return broken*(1.-.17*pool);""",ins,3,-300,-360),prop.MP_BASE_COLOR)
    g.put(g.custom("return clamp(.35+.46*R-.34*smoothstep(.51,.78,H.g+.12*(R-.5)),.23,.96);",ins,1,-300,100),prop.MP_ROUGHNESS)
    g.put(orm,prop.MP_AMBIENT_OCCLUSION,'R')
    g.put(mark,prop.MP_OPACITY_MASK,'G')
    g.put(grit,prop.MP_NORMAL,'RGB')
    g.finish()

def hardscape(name,kind):
    g=Graph(art+name)
    local=surface_space(g)
    color=g.node(u.MaterialExpressionVertexColor,-1020,-440)
    scan=g.tex(art+'T_Field_SurfaceWear',st.SAMPLERTYPE_COLOR,-130,g.uv('float2((P.x+.74*P.y)/316.,(P.z-.18*P.x)/443.)',-130))
    fine=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,130,g.uv('float2(P.x-.63*P.y,P.z+.31*P.y)/177.',130))
    weather=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,420,g.uv('float2(P.x+.83*P.y,P.z+.17*P.y)/float2(105.,710.)',440))
    ins=[('P',local,''),('Paint',color,''),('Patina',scan,'RGB'),('F',fine,'RGB'),('H',weather,'RGB')]
    code="""
float streak=saturate((.61-H.g)*2.1+.12*(F.g-.5));
float oxide=saturate((Patina.r-Patina.b)*2.8-.045)*(.55+streak);
float base=smoothstep(-16.,88.,P.z+18.*(F.r-.5));
float value=dot(Patina,float3(.23,.63,.14));
float grit=clamp(.63+F.r*.68+.81*(H.r-.5),.44,1.42);
"""
    if kind=='barrier':
        code+="""
float3 slab=lerp(float3(.13,.132,.127),float3(.37,.346,.296),F.g);
float d=frac((P.x+.79*P.z)/66.);
float3 hazard=lerp(float3(.032,.029,.025),float3(.78,.388,.043),smoothstep(.47,.52,d));
float band=smoothstep(53.,56.,P.z)*(1.-smoothstep(92.,95.,P.z));
float wear=smoothstep(.25,.55,F.r+.23*H.r-.12*oxide);
float seam=step(.48,abs(frac(P.x/140.)-.5));
return lerp(slab,hazard,wear*band)*grit*(.47+.53*base)*(1.-.21*seam);
"""
    elif kind=='basalt':
        code+="""
float layer=abs(frac((P.z+P.y*.12+H.r*18.+F.g*5.)/97.)-.5);
float chip=1.-smoothstep(.02,.07,layer);
float3 rock=lerp(float3(.035,.033,.035),float3(.14,.114,.103),F.g);
return rock*grit*(.79+.54*value)*(1.-.41*chip)*(.62+.38*base);
"""
    else:
        code+="""
float3 enamel=Paint*clamp(.55+1.33*value,.58,1.32);
float3 rust=lerp(float3(.075,.040,.023),float3(.31,.112,.035),F.g);
float3 metal=lerp(enamel,rust,saturate(oxide*.78));
return metal*(.97-.26*streak+.18*(F.r-.5))*(.57+.43*base);
"""
    g.put(g.custom(code,ins,3,-240,-370),prop.MP_BASE_COLOR)
    g.put(g.custom("return normalize(float3((float2(X,Y)-.5)*"+('1.27' if kind!='iron' else '.47')+",1.));",
              [('X',fine,'B'),('Y',fine,'A')],3,-210,10),prop.MP_NORMAL)
    g.put(g.custom("return "+('.37+.42*R' if kind=='iron' else '.61+.29*R')+";",[('R',weather,'R')],1,-230,240),prop.MP_ROUGHNESS)
    if kind=='iron':
        g.put(g.custom("return .18+.23*R;",[('R',fine,'R')],1,-210,431),prop.MP_METALLIC)
    g.finish()

if __name__=='__main__':
    install()
    asphalt()
    hardscape('M_CastJersey','barrier')
    hardscape('M_ColumnRock','basalt')
    hardscape('M_Field_WeatheredPaint','iron')
    u.log('INDUSTRIAL_SURFACES_COMPLETE')
