"""Refresh the native road, rally and salvage materials without changing geometry or collision."""
from pathlib import Path
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0,str(project/"Tools/DownloadedMaps"))
import install_mountain_surfaces as mountains

art="/Game/DustCircuit/Districts/Art/"
loot="/Game/DustCircuit/Loot/"
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
prop=u.MaterialProperty
st=u.MaterialSamplerType
ot=u.CustomMaterialOutputType


def asset(path):
    obj=lib.load_asset(path)
    assert obj,path
    return obj


class Graph:
    def __init__(self,path):
        if not lib.does_asset_exist(path):
            folder,name=path.rsplit("/",1)
            self.mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
        else:
            self.mat=asset(path)
        if path!=loot+"M_SupplyHardware":
            edit.delete_all_material_expressions(self.mat)
        self.pos=self.node(u.MaterialExpressionWorldPosition,-1730,-30)

    def node(self,kind,x,y):
        return edit.create_material_expression(self.mat,kind,x,y)

    def custom(self,code,inputs,channels,x,y):
        n=self.node(u.MaterialExpressionCustom,x,y)
        pins=[]
        for name,source,channel in inputs:
            pin=u.CustomInput()
            pin.set_editor_property('input_name',name)
            pins.append(pin)
        n.set_editor_property("inputs",pins)
        n.set_editor_property("code",code)
        n.set_editor_property("output_type",[None,ot.CMOT_FLOAT1,ot.CMOT_FLOAT2,ot.CMOT_FLOAT3][channels])
        for name,source,channel in inputs:
            assert edit.connect_material_expressions(source,channel,n,name),name
        return n

    def tex(self,path,kind,y,uv=None):
        n=self.node(u.MaterialExpressionTextureSample,-940,y)
        n.texture=asset(path)
        n.sampler_type=kind
        if uv:
            assert edit.connect_material_expressions(uv,"",n,"UVs")
        return n

    def uv(self,code,y):
        return self.custom("return "+code+";",[("P",self.pos,"")],2,-1310,y)

    def put(self,n,slot,pin=""):
        assert edit.connect_material_property(n,pin,slot)

    def finish(self):
        edit.recompile_material(self.mat)
        assert lib.save_loaded_asset(self.mat,False)
        u.log("WORLD_SHADER "+self.mat.get_name())


def surface(key,soil,road,strength,coarse):
    g=Graph(art+"M_Field_Ground_"+key)
    grain=art+"T_MountainGrain"
    # The grain tile stores two independent stone/soil signals and a two-channel normal.
    fine=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,-120,g.uv("P.xy/247.",-120))
    large=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,150,g.uv("float2(.8*P.x+.6*P.y,-.6*P.x+.8*P.y)/1507.",150))
    macro=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,430,g.uv("float2(-P.y,P.x)/7820.",430))
    # Rotate the second scan relative to the first. The broad wash controls
    # where a bank exposes pebbles instead of repeating one gravel tile.
    scan="port" if key=="port" else "relay" if key=="relay" else "caldera"
    photo_uv=g.uv("float2(.6*P.x-.8*P.y,.8*P.x+.6*P.y)/438.",710)
    mineral=g.tex(art+"T_"+scan+"_color",st.SAMPLERTYPE_COLOR,710,photo_uv)
    relief=g.tex(art+"T_"+scan+"_normal",st.SAMPLERTYPE_NORMAL,957,photo_uv)
    ins=[("G",fine,"RGB"),("N",large,"RGB"),("H",macro,"RGB"),("Stone",mineral,"RGB")]
    base=g.tex(art+"T_"+key+"_color",st.SAMPLERTYPE_COLOR,-700,g.uv("P.xy/670.",-700))
    routes=g.tex(art+"T_Field_Tracks_"+key,st.SAMPLERTYPE_MASKS,-440,g.uv("P.xy/240000.+.5",-440))
    sheet=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,1210,g.uv("float2(.977*P.x+.214*P.y,-.214*P.x+.977*P.y)/float2(391.,1531.)",1210))
    ins.extend([("MapColor",base,"RGB"),("Mask",routes,"RGB"),("Sheet",sheet,"RGB")])
    code="float3 Base=MapColor*"+soil+";"
    mean={"caldera":.18,"port":.106,"relay":.69}[scan]
    code+="""
float mineral=clamp(dot(Stone,float3(.24,.64,.12))/MEAN,.43,1.95);
float patch=saturate(.52+(H.r-.5)*1.93+(N.g-.5)*.96+(G.r-.5)*.33);
float gravel=clamp(.98+(G.r-.5)*1.2+(G.g-.5)*.48+(N.r-.5)*.81,.35,1.74)*lerp(1.,mineral,.47);
float3 wash=lerp(float3(.54,.51,.49),float3(1.30,1.24,1.14),patch);
float3 land=Base*wash*lerp(1.,gravel,COARSE)*lerp(1.,mineral,.36*(1.-patch));
float basin=smoothstep(.24,.82,H.g+(N.g-.5)*.73+(Sheet.r-.5)*.37);
float ridge=clamp(.98+.68*(Sheet.r-.5)+.57*(N.g-.5),.53,1.39);
land*=lerp(DRY,DAMP,basin)*ridge;
float3 aggregate=ROAD*gravel*lerp(.81,1.08,patch)*lerp(.7,1.31,Sheet.g);
float shoulder=smoothstep(.04,.57,Mask.r+(G.r-.5)*.12+(Sheet.g-.5)*.16);
float bed=smoothstep(.29,.79,Mask.r+(N.g-.5)*.18+(G.r-.5)*.17);
float compact=smoothstep(.048,.39,Mask.g);
float3 chip=lerp(land,aggregate*.67,.60*shoulder);
float3 result=lerp(chip,aggregate,bed)*(1.-compact*(.22+.16*G.g));
float flake=saturate(.71+(Sheet.r-.5)*1.4+(G.r-.5)*.91);
return lerp(result,float3(.75,.45,.095),saturate(Mask.b*1.5)*flake);
""".replace("ROAD",road).replace("COARSE",str(coarse)).replace("MEAN",str(mean))
    tones={
        "relay":("float3(1.06,1.05,1.)","float3(.64,.75,.87)"),
        "port":("float3(1.14,1.07,.98)","float3(.44,.54,.66)"),
        "cinder":("float3(1.19,1.08,.94)","float3(.74,.55,.46)"),
        "caldera":("float3(1.18,.96,.83)","float3(.51,.57,.67)")}
    code=code.replace("DRY",tones[key][0]).replace("DAMP",tones[key][1])
    g.put(g.custom(code,ins,3,-300,-205),prop.MP_BASE_COLOR)
    normal=g.custom("""
float2 bump=float2(.6*S.x+.8*S.y,-.8*S.x+.6*S.y);
float2 v=(float2(X,Y)*2.-1.)*STRENGTH+.72*bump;
return normalize(float3(v,1.));
""".replace("STRENGTH",str(strength)),[("X",fine,"B"),("Y",fine,"A"),("S",relief,"RGB")],3,-290,90)
    g.put(normal,prop.MP_NORMAL)
    gloss=".54+.28*G-.37*smoothstep(.51,.76,N+.15*(G-.5))" if key=="port" else ".50+.34*G+.16*N"
    g.put(g.custom("return clamp("+gloss+"-.21*smoothstep(.04,.36,Rut),.24,.98);",
                   [("G",fine,"G"),("N",large,"R"),("Rut",routes,"G")],1,-280,325),prop.MP_ROUGHNESS)
    g.finish()


def crate():
    # The vehicle class holds the crate material in memory. Leave a complete
    # graph untouched when rebuilding the surrounding terrain and course shaders.
    path=loot+"M_SupplyHardware"
    if lib.does_asset_exist(path) and edit.get_material_property_input_node(asset(path),prop.MP_BASE_COLOR):
        return
    g=Graph(path)
    # Work in crate space, including rotated supplies. Width and depth are 130 cm.
    p=g.node(u.MaterialExpressionTransformPosition,-1310,-430)
    p.set_editor_property("transform_source_type",u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    p.set_editor_property("transform_type",u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    assert edit.connect_material_expressions(g.pos,"",p,"")
    wood=g.tex(loot+"T_SupplyWoodColor",st.SAMPLERTYPE_COLOR,-170)
    normal=g.tex(loot+"T_SupplyWoodNormal",st.SAMPLERTYPE_NORMAL,110)
    rough=g.tex(loot+"T_SupplyWoodRoughness",st.SAMPLERTYPE_LINEAR_COLOR,410)
    band=g.custom("""
float3 q=abs(float3(P.xy,P.z-65.));
float u=min(q.x,q.y);
float strap=abs(u-41.);
if(q.z>59.) strap=min(abs(q.x-41.),abs(q.y-41.));
float w=clamp(fwidth(strap),.22,4.);
float webbing=1.-smoothstep(4.-w,4.+w,strap);
float cap=smoothstep(50.,51.,u)*smoothstep(51.,52.,q.z);
float stripe=1.-smoothstep(7.,8.,abs(P.z-93.));
return float3(webbing,cap,stripe);
""",[("P",p,"")],3,-815,-460)
    color=g.custom("""
float soil=lerp(.52,1.,smoothstep(1.,32.,P.z));
float weather=saturate(.48+Wood.r*.86-R*.14);
float3 oak=Wood*float3(.56,.45,.35)*soil;
float3 stencil=lerp(float3(.97,.31,.017),float3(.018,.023,.021),step(.55,frac(((abs(P.x)>abs(P.y)?P.y:P.x)+P.z*.67)/22.)));
float3 band=lerp(oak,stencil*weather,A.b*.92);
band=lerp(band,float3(.97,.35,.022)*weather,A.r);
return lerp(band,float3(.065,.071,.077)*(.55+Wood.r),A.g);
""",[("P",p,""),("A",band,""),("Wood",wood,"RGB"),("R",rough,"R")],3,-260,-310)
    g.put(color,prop.MP_BASE_COLOR)
    g.put(normal,prop.MP_NORMAL,"RGB")
    masks=[("A",band,""),("R",rough,"R")]
    g.put(g.custom("return lerp(lerp(clamp(R,.52,.92),.48,A.r),.36,A.g);",masks,1,-250,90),prop.MP_ROUGHNESS)
    g.put(g.custom("return A.g*.73;",[("A",band,"")],1,-250,300),prop.MP_METALLIC)
    edit.set_material_usage(g.mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    g.finish()


def install(ground_only=False):
    for spec in [
        ("cinder","float3(1.03,.82,.63)","float3(.189,.104,.054)",.57,.65),
        ("relay","float3(.96,1.,1.05)","float3(.245,.316,.37)",.38,.29),
        ("port","float3(.72,.78,.84)","float3(.057,.063,.069)",.47,.56),
        ("caldera","float3(.72,.57,.52)","float3(.132,.081,.06)",.65,.68)]:
        surface(*spec)
    sys.path.insert(0,str(project/"Tools/Production"))
    from author_ground18 import courses
    courses()
    mountains.make_material(asset(art+"T_MountainGrain"),asset(art+"T_MountainRoutes_Terrain001"))
    if ground_only:
        return
    crate()
    box=asset(loot+"SM_MysteryCrate")
    box.set_material(0,asset(loot+"M_SupplyHardware"))
    assert lib.save_loaded_asset(box,False)
    u.log("WORLD_SHADER_COMPLETE")


if __name__=="__main__":
    install()
