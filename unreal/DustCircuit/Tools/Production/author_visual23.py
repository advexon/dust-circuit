"""Author the district optics, weather, geological relief and track materials in Unreal."""
from pathlib import Path
import json
import math
import sys
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0] = [str(project/"Tools/Production"), str(project/"Tools/DepotArt")]
from author_world_finish import Graph, art, asset, lib, edit, prop, st
from skyline_kit import PALETTES, DISTRICTS

FIELD = art+"T_WeatherField"
SCREE = art+"T_Scree"
# Key temperature, sun elevation, direct and diffuse intensity, haze, maximum
# optical thickness, scatter tint, exposure trim and colour response.
LOOKS = [
    (4780,18,8.45,1.11,.0041,.26,(.56,.48,.39),-.33,.92),
    (6120,24,5.45,1.04,.0098,.44,(.54,.62,.72),-.19,.87),
    (5590,27,7.8,1.04,.0049,.28,(.45,.55,.63),-.25,.87),
    (4100,15,8.5,1.07,.0061,.31,(.61,.45,.35),-.32,.90),
    (5190,21,7.8,1.10,.0033,.36,(.52,.58,.65),-.22,.88),
    (5500,25,7.1,1.09,.0039,.36,(.44,.53,.61),-.20,.85),
    (5060,20,8.1,1.19,.0051,.31,(.51,.55,.56),-.24,.84),
    (4680,17,7.8,1.04,.0049,.29,(.48,.47,.45),-.26,.88)
]
YAW = (78,-53,29,123,-30,-30,-30,-30)


def triple(vals):
    return "float3("+",".join("%.5f"%x for x in vals)+")"


def light_axis(i):
    pitch, yaw = math.radians(LOOKS[i][1]), math.radians(YAW[i])
    return triple((-math.cos(pitch)*math.cos(yaw),-math.cos(pitch)*math.sin(yaw),math.sin(pitch)))


def data_texture(path):
    task = u.AssetImportTask()
    task.filename = str(project/'Saved'/(path.rsplit('/',1)[1]+'.png'))
    task.destination_path = art.rstrip('/')
    task.automated = True
    task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    layer = asset(path)
    layer.set_editor_property('srgb',False)
    layer.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
    assert lib.save_loaded_asset(layer,False)


def dome(i):
    # Separate sky materials for the race circuits keep their sun directions
    # aligned with their shadows even though they share a panoramic texture.
    key = list(DISTRICTS)[i]
    suffix = ('cinder','relay','port','caldera','Terrain001','Terrain002','port','port')[i]
    sky = ('MountainSky_' if i in (4,5) else 'Sky_') + suffix
    g = Graph(art+'M_'+(sky if i<6 else 'Sky_'+key))
    g.mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    g.mat.set_editor_property('two_sided',True)
    g.mat.set_editor_property('is_sky',True)
    pano = g.tex(art+'T_'+(sky if i in (4,5) else suffix+'_sky'),st.SAMPLERTYPE_COLOR,-600)
    ray = g.node(u.MaterialExpressionCameraVectorWS,-1720,180)
    timer = g.node(u.MaterialExpressionTime,-1720,460)
    # Camera rays avoid parallax from a finite dome, including near the edge of
    # a 4 km arena. No wrapping discontinuity at north.
    sky_uv = g.custom("""
float3 d=-normalize(Ray);
return d.xy*(.155/(.115+max(d.z,0.)))+float2(.00096,.00034)*Clock;
""",[('Ray',ray,''),('Clock',timer,'')],2,-1320,130)
    sheet = g.tex(FIELD,st.SAMPLERTYPE_MASKS,100,sky_uv)
    blue = [(.125,.259,.406),(.212,.284,.368),(.085,.228,.419),(.13,.166,.249),(.111,.236,.42),(.088,.22,.391),(.09,.232,.36),(.112,.207,.346)][i]
    light = [ (1.32,1.01,.74),(.98,1.05,1.14),(1.08,1.04,.96),(1.45,.84,.47),(1.19,1.06,.91),(1.07,1.11,1.15),(1.12,1.01,.87),(1.26,1.01,.74)][i]
    fill = (.55,.30,.47,.42,.49,.41,.46,.49)[i]
    code = """
float3 d=-normalize(Ray);
float height=max(0.,d.z);
float facing=saturate(dot(d,Sun));
float3 atmosphere=lerp(Mist*1.23,Blue,smoothstep(-.01,.46,height));
float3 original=Photo*float3(.89,.94,1.05);
float3 clear=lerp(atmosphere,original,.38);
float mask=smoothstep(Base-.085,Base+.14,Layer.r+.11*(Layer.b-.5));
float light=saturate(.17+Layer.g*.91-.26*Layer.r);
float3 clouds=lerp(float3(.22,.266,.322),Light,light);
clouds+=Light*pow(facing,11.)*(.22+light*.53);
float3 sky=lerp(clear,clouds,mask*smoothstep(.005,.145,height));
float haze=pow(facing,8.)*.26+pow(facing,56.)*.64+pow(facing,640.)*1.1;
sky+=Light*(haze+smoothstep(.999935,.999987,facing)*12.)*(1.-mask*.86);
return max(.005,lerp(sky,Mist*1.17,.37*(1.-smoothstep(-.02,.082,height))));
""".replace("Light",triple(light)).replace("Mist",triple(LOOKS[i][6])).replace("Sun",light_axis(i)).replace("Blue",triple(blue)).replace("Base",str(fill))
    g.put(g.custom(code,[('Ray',ray,''),('Photo',pano,'RGB'),('Layer',sheet,'RGB')],3,-365,-42),prop.MP_EMISSIVE_COLOR)
    g.finish()
    return g.mat


def escarpment(key):
    low, rock, line = PALETTES[key]
    g=Graph(art+'Verge/M_Escarpment_'+key)
    vertex=g.node(u.MaterialExpressionVertexColor,-1130,-530)
    normal=g.node(u.MaterialExpressionVertexNormalWS,-1170,-310)
    slope=g.node(u.MaterialExpressionVertexInterpolator,-850,-310)
    assert edit.connect_material_expressions(normal,'',slope,'')
    # World-scale bedding, separate fissures and a finer rock scan on a
    # different projection. The valleys hold more dust than the upper faces.
    folds=g.tex(FIELD,st.SAMPLERTYPE_MASKS,-55,g.uv('float2(.91*P.x+.41*P.y+P.z*.21,.91*P.y-.41*P.x-.76*P.z)/62400.',-55))
    ribs=g.tex(SCREE,st.SAMPLERTYPE_MASKS,166,g.uv('float2(.68*P.x+.73*P.y+.21*P.z,.17*P.x-.13*P.y+P.z)/float2(38800.,47100.)',166))
    rockface=g.tex(SCREE,st.SAMPLERTYPE_MASKS,712,g.uv('float2(.73*P.x-.68*P.y-.31*P.z,.41*P.y+P.z)/float2(10500.,15800.)',712))
    g.mat.set_editor_property('tangent_space_normal',False)
    detail=g.custom("""
float3 n=normalize(Up);
float3 ridge=(G.g-.5)*float3(.68,.73,.21)+(Gy-.5)*float3(.14,-.11,.82);
float3 flake=(F.g-.5)*float3(.73,-.68,-.31)+(Fy-.5)*float3(0.,.27,.66);
float3 delta=1.18*ridge+.76*flake;
return normalize(n+(delta-n*dot(delta,n))*lerp(.62,1.,smoothstep(.02,.39,1.-abs(n.z))));
""",[('Up',slope,''),('G',ribs,'RGB'),('Gy',ribs,'A'),('F',rockface,'RGB'),('Fy',rockface,'A')],3,-463,817)
    g.put(detail,prop.MP_NORMAL)
    scan=g.tex(art+'T_caldera_color',st.SAMPLERTYPE_COLOR,410,g.uv('float2(P.x-.46*P.y-.95*P.z,P.y+.46*P.x+.87*P.z)/2940.',410))
    code="""
float3 n=normalize(Up);
float steep=1.-abs(n.z);
float occlusion=saturate(.50*G.b+.32*F.b+.18*G.r);
float exposure=saturate(.73*V.g+.32*(B.b-.5)+.80*(occlusion-.5));
float shelf=.37*B.b+.39*G.r+.24*F.b;
float level=V.r+.24*(B.r-.5)+.11*(G.b-.5);
float crest=smoothstep(.11,.45,steep+.34*(shelf-.44));
float bare=max(crest,smoothstep(.12,.55,level));
float vein=clamp(dot(Stone,float3(.26,.62,.12))*5.4,.52,1.64);
float layer=sin(P.z*.00124+P.x*.00017+5.1*B.r+1.4*G.b);
float cut=smoothstep(.33,.69,shelf+.042*layer);
float3 soil=LOW*lerp(.56,1.67,B.r);
float3 cliff=ROCK*lerp(.58,1.57,cut)*lerp(.72,1.29,G.r)*lerp(1.,vein,.62);
float3 albedo=lerp(soil,cliff,bare);
float snow=smoothstep(LINE,LINE+.069,level-.41*steep-.10*n.y+.21*(B.b-.50)+.34*(G.r-.5)+.14*(F.r-.5));
float incline=lerp(steep,1.-abs(N.z),.61)+.27*(.54-occlusion);
snow*=1.-smoothstep(.22,.52,incline);
albedo=lerp(albedo,float3(.56,.63,.70)*(.73+.32*G.b),snow);
return albedo*lerp(.20,1.45,exposure)*lerp(1.,.90,V.b);
""".replace('ROCK',triple(rock)).replace('LOW',triple(low)).replace('LINE',str(line))
    ins=[('Up',slope,''),('V',vertex,''),('B',folds,'RGB'),('G',ribs,'RGB'),('Stone',scan,'RGB'),('P',g.pos,'')]
    shaded=g.custom(code,ins+[('N',detail,''),('F',rockface,'RGB')],3,-365,-284)
    g.put(shaded,prop.MP_BASE_COLOR)
    # Include indirect sky bounce on steep faces even with dynamic GI off.
    g.put(g.custom("return A*float3(.19,.225,.28)+float3(.015,.024,.035)*V.b;",[('A',shaded,''),('V',vertex,'')],3,-134,128),prop.MP_EMISSIVE_COLOR)
    g.put(g.custom('return .88+.09*B;',[('B',ribs,'B')],1,-241,384),prop.MP_ROUGHNESS)
    g.finish()


def lighting(index,sky):
    key=list(DISTRICTS)[index]
    levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    assert levels.load_level('/Game/DustCircuit/Districts/Royale/'+key)
    temp,angle,sun,fill,haze,limit,air,exposure,sat=LOOKS[index]
    found=[]
    for a in actors.get_all_level_actors():
        if isinstance(a,u.DirectionalLight):
            found.append('sun')
            c=a.light_component
            c.modify()
            for name,val in dict(temperature=float(temp),intensity=sun,light_source_angle=1.12,contact_shadow_length=.061,shadow_bias=.35,shadow_slope_bias=.43).items():
                c.set_editor_property(name,val)
            a.set_actor_rotation(u.Rotator(roll=0,pitch=-angle,yaw=YAW[index]),False)
        elif isinstance(a,u.SkyLight):
            found.append('fill')
            c=a.light_component
            c.modify()
            c.set_editor_property('intensity',fill)
            c.set_light_color(u.LinearColor(.96,.99,1.,1.))
        elif isinstance(a,u.ExponentialHeightFog):
            found.append('fog')
            c=a.get_component_by_class(u.ExponentialHeightFogComponent)
            c.modify()
            for name,val in dict(fog_density=haze,fog_max_opacity=limit,fog_height_falloff=.056,start_distance=6800.,fog_inscattering_luminance=u.LinearColor(*air,1.)).items():
                c.set_editor_property(name,val)
        elif isinstance(a,u.PostProcessVolume) and a.actor_has_tag('DistrictAtmosphere'):
            found.append('film')
            a.modify()
            post=a.get_editor_property('settings')
            values=dict(auto_exposure_bias=exposure,color_saturation=u.Vector4(1.,1.,1.,sat),
                color_contrast=u.Vector4(1.,1.,1.,1.062),color_gain_shadows=u.Vector4(.958,.998,1.052,1.),
                color_gain_highlights=u.Vector4(1.023,1.004,.976,1.),
                vignette_intensity=.265,bloom_intensity=.21,ambient_occlusion_intensity=1.29,ambient_occlusion_radius=122.)
            for k,v in values.items():
                post.set_editor_property('override_'+k,True)
                post.set_editor_property(k,v)
            a.set_editor_property('settings',post)
        elif isinstance(a,u.StaticMeshActor):
            c=a.static_mesh_component
            if c.static_mesh and c.static_mesh.get_name()=='SM_DesertSky':
                found.append('sky')
                c.modify()
                c.set_material(0,sky)
    assert sorted(found)==['fill','film','fog','sky','sun'],(key,found)
    assert levels.save_current_level()
    u.log_warning('PC023 Lit '+key)

def surface_layer(path,plant=False):
    # Preserve the existing scan, route masks and normals. Bake a shared
    # kilometre-scale light field and a separate local material variation.
    mat=asset(path)
    base=edit.get_material_property_input_node(mat,prop.MP_BASE_COLOR)
    assert base, path
    if isinstance(base,u.MaterialExpressionCustom) and 'DC_WEATHER_23' in base.get_editor_property('code'):
        return
    g=object.__new__(Graph)
    g.mat=mat
    g.pos=g.node(u.MaterialExpressionWorldPosition,-1890,1530)
    mask=g.tex(FIELD,st.SAMPLERTYPE_MASKS,1570,g.uv('float2(.8*P.x+.6*P.y,.8*P.y-.6*P.x)/167400.',1570))
    var=g.tex(FIELD,st.SAMPLERTYPE_MASKS,1820,g.uv('float2(.61*P.x-.79*P.y,.79*P.x+.61*P.y)/9600.',1820))
    variation="""
float3 sun=lerp(float3(.68,.755,.84),float3(1.14,1.10,1.03),smoothstep(.16,.79,W.g));
float drift=lerp(.81,1.12,smoothstep(.08,.78,F.b));
"""
    if plant:
        tone="""
float3 neutral=dot(Source,float3(.25,.62,.13)).xxx;
float leaf=smoothstep(.009,.074,Source.g-min(Source.r,Source.b));
float3 paint=lerp(Source,neutral,.36*leaf);
return paint*lerp(float3(1.,1.,1.),float3(1.024,.82,.87),leaf)*sun*drift;
"""
    else:
        tone="""
float basin=smoothstep(.42,.77,W.b+(F.b-.5)*.44);
float soil=smoothstep(.39,.75,F.r+(F.b-.5)*.2);
float3 damp=lerp(float3(1.08,1.026,.937),float3(.69,.75,.83),basin);
return Source*sun*damp*lerp(.91,1.15,soil)*drift;
"""
    stage=g.custom('// DC_WEATHER_23\n'+variation+tone,[('Source',base,''),('W',mask,'RGB'),('F',var,'RGB')],3,-75,1350)
    g.put(stage,prop.MP_BASE_COLOR)
    g.finish()


if __name__=='__main__':
    data_texture(FIELD)
    data_texture(SCREE)
    for palette in PALETTES:
        escarpment(palette)
    skies=[dome(i) for i in range(8)]
    for name in ('M_Broadleaf','M_Conifer','M_Meadow'):
        surface_layer(art+'Verge/'+name,True)
    for name in ('M_Field_Ground_cinder','M_Field_Ground_caldera','M_Field_Ground_relay','M_Field_Ground_port',
                 'M_Course_terrain','M_Course_track','M_Course_terraintransition','M_Course_Infield','M_MountainSurface'):
        surface_layer(art+name)
    surface_layer('/Game/DownloadedMaps/SmallCircuit/M_Road')
    for i,sky in enumerate(skies):
        lighting(i,sky)
    u.log_warning('PC023 OPTICS_COMPLETE')
