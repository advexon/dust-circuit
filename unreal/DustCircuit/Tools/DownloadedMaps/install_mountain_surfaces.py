"""Import the baked route masks and install terrain-conforming gravel on the mountain arenas.

Run bake_mountain_surfaces.py before invoking this script with UnrealEditor-Cmd.
"""
from pathlib import Path

import unreal as u

lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
src = project / "Saved/DistrictExpansion"
folder = "/Game/DustCircuit/Districts/Art"
mountains = ("Terrain001", "Terrain002")


def texture(name, clamp):
    if "-ReuseMountainTiles" in u.SystemLibrary.get_command_line() and lib.does_asset_exist(folder+"/"+name):
        return lib.load_asset(folder+"/"+name)
    task = u.AssetImportTask()
    task.filename = str(src / (name + ".png"))
    task.destination_path = folder
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    assets.import_asset_tasks([task])
    tex = lib.load_asset(folder + "/" + name)
    assert tex, name
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_BC7)
    # With one mask per 4 km district its native texel density matches the survey
    # mesh. The shared grain tile is tiny and needed at full detail near the car.
    tex.set_editor_property("never_stream", not clamp)
    if clamp:
        tex.set_editor_property("address_x", u.TextureAddress.TA_CLAMP)
        tex.set_editor_property("address_y", u.TextureAddress.TA_CLAMP)
    assert lib.save_loaded_asset(tex, False)
    return tex


def make_material(grain, routes):
    name = "M_MountainSurface"
    path = folder + "/" + name
    mat = lib.load_asset(path) if lib.does_asset_exist(path) else assets.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)

    def node(cls, x, y):
        return edit.create_material_expression(mat,cls,x,y)
    def wire(src, out, dst, pin):
        assert edit.connect_material_expressions(src,out,dst,pin),(out,pin)
    def shader(code, inputs, output, x, y):
        n = node(u.MaterialExpressionCustom,x,y)
        pins=[]
        for name,_,_ in inputs:
            pin=u.CustomInput()
            pin.set_editor_property("input_name",name)
            pins.append(pin)
        n.set_editor_property("inputs",pins)
        n.set_editor_property("code",code)
        n.set_editor_property("output_type",output)
        for pin,source,channel in inputs:
            wire(source,channel,n,pin)
        return n
    def sample(tex, uv, x, y, parameter=None, data=True):
        n = node(u.MaterialExpressionTextureSampleParameter2D if parameter else u.MaterialExpressionTextureSample,x,y)
        if parameter:
            n.set_editor_property("parameter_name",parameter)
        n.texture=tex
        n.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR if data else u.MaterialSamplerType.SAMPLERTYPE_COLOR
        if uv:
            wire(uv,"",n,"UVs")
        return n
    def tint(label, values, y):
        n=node(u.MaterialExpressionVectorParameter,-620,y)
        n.set_editor_property("parameter_name",label)
        n.set_editor_property("default_value",u.LinearColor(*values,1))
        return n
    def assign(n, prop):
        assert edit.connect_material_property(n,"",prop)

    pos=node(u.MaterialExpressionWorldPosition,-1350,140)
    kinds=u.CustomMaterialOutputType
    # Both masks cover the same four-kilometre bounds, centred at world zero.
    route_uv=shader("return P.xy/400000.+.5;",[("P",pos,"")],kinds.CMOT_FLOAT2,-1120,-300)
    grain_uv=shader("return P.xy/265.;",[("P",pos,"")],kinds.CMOT_FLOAT2,-1120,80)
    broad_uv=shader("return float2(.8*P.x+.6*P.y,-.6*P.x+.8*P.y)/1975.;",
                    [("P",pos,"")],kinds.CMOT_FLOAT2,-1120,370)
    route=sample(routes,route_uv,-870,-330,"Routes")
    tiny=sample(grain,grain_uv,-870,80)
    broad=sample(grain,broad_uv,-870,380)
    albedo=sample(lib.load_asset("/Game/DownloadedMaps/Terrain001/T_Terrain001_2K_Color"),None,-840,-590,"Survey",False)
    vertex_up=node(u.MaterialExpressionVertexNormalWS,-900,670)
    normals=node(u.MaterialExpressionVertexInterpolator,-590,670)
    wire(vertex_up,"",normals,"")
    mineral=tint("Bedrock",(.120,.092,.071),430)
    road=tint("TrackSoil",(.175,.126,.077),250)

    color=shader("""
float relief=saturate((1.-abs(Up.z)) * 3.0);
float3 stone=Rock*(.52+.85*Fine.g+.24*Broad.g);
float3 soil=Base*(.55+.72*Fine.r+.30*Broad.r);
float bare=saturate(.12+relief*.72+(Broad.g-.5)*.72);
// Fade into alpine heath between cliff faces. Break up the low-resolution survey
// with two scales of stone grain while keeping the road mask independent.
float meadow=saturate((.94-relief*1.28)+(Broad.r-.56)*1.86+(Fine.g-.5)*.56);
float3 heath=lerp(float3(.052,.068,.025),float3(.216,.162,.055),saturate(Broad.g*.85+Fine.r*.22));
float3 slope=lerp(soil,stone,bare)*(.47+.56*Fine.g+.45*Broad.r);
float3 land=lerp(slope,heath*(.53+.75*Fine.r),meadow*.77);
float d=Route.r*16.;
float variation=(Broad.g-.5)*2.25+(Fine.r-.5)*.48;
float edge=d+variation;
float road=max(1.-smoothstep(3.8,5.5,edge),Route.b*.76);
float verge=max(1.-smoothstep(4.8,7.7,edge),Route.b);
float px=max(length(ddx(P.xy)),length(ddy(P.xy)));
float distant=saturate((px-72.)/250.);
road=lerp(road,Route.g,distant);
verge=lerp(verge,Route.g,distant);
float tread=1.-smoothstep(.16,.53,min(abs(d-1.12),abs(d-3.18)) + .19*(Broad.r-.5));
float wear=tread*(.53+.47*Broad.r)*(1.-distant);
float3 grit=Track*(.22+Fine.r*1.16+Broad.g*.34);
float3 bank=lerp(land,grit*.78,.62)*(.79+.40*Fine.g);
float3 travelled=grit*(1.02-.34*wear);
return lerp(lerp(land,bank,verge),travelled,road);
""",[("P",pos,""),("Base",albedo,"RGB"),("Route",route,"RGB"),("Fine",tiny,"RGB"),
     ("Broad",broad,"RGB"),("Up",normals,""),("Rock",mineral,""),("Track",road,"")],kinds.CMOT_FLOAT3,-210,-120)
    normal=shader("""
float2 relief=(float2(X,Y)*2.-1.)*.77;
return float3(relief,sqrt(saturate(1.-dot(relief,relief))));
""",[("X",tiny,"B"),("Y",tiny,"A")],kinds.CMOT_FLOAT3,-220,280)
    rough=node(u.MaterialExpressionConstant,-210,525)
    rough.r=.93
    spec=node(u.MaterialExpressionConstant,-210,645)
    spec.r=.16
    assign(color,u.MaterialProperty.MP_BASE_COLOR)
    assign(normal,u.MaterialProperty.MP_NORMAL)
    assign(rough,u.MaterialProperty.MP_ROUGHNESS)
    assign(spec,u.MaterialProperty.MP_SPECULAR)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat


def install():
    grain=texture("T_MountainGrain",False)
    routes={key:texture("T_MountainRoutes_"+key,True) for key in mountains}
    master=make_material(grain,routes[mountains[0]])
    for key in mountains:
        name="MI_MountainSurface_"+key
        path=folder+"/"+name
        mat=lib.load_asset(path) if lib.does_asset_exist(path) else assets.create_asset(name,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        edit.set_material_instance_parent(mat,master)
        edit.set_material_instance_texture_parameter_value(mat,"Routes",routes[key])
        edit.set_material_instance_texture_parameter_value(mat,"Survey",lib.load_asset("/Game/DownloadedMaps/"+key+"/T_"+key+"_2K_Color"))
        if key=="Terrain002":
            edit.set_material_instance_vector_parameter_value(mat,"TrackSoil",u.LinearColor(.126,.112,.090,1))
            edit.set_material_instance_vector_parameter_value(mat,"Bedrock",u.LinearColor(.075,.088,.095,1))
        edit.update_material_instance(mat)
        assert lib.save_loaded_asset(mat,False)

        assert levels.load_level("/Game/DustCircuit/Districts/Royale/"+key)
        terrain=[a for a in actors.get_all_level_actors() if a.actor_has_tag("PrimaryRoad")]
        assert len(terrain)==1,key
        terrain[0].modify()
        terrain[0].static_mesh_component.modify()
        terrain[0].static_mesh_component.set_material(0,mat)
        # Retain the old mesh component and its serialized collision settings.
        # Its replacement is painted into the terrain, so only its drawing changes.
        for a in actors.get_all_level_actors():
            if a.actor_has_tag("RoyaleCourse") and a.get_actor_label()=="Gravel trails":
                a.modify()
                a.static_mesh_component.modify()
                a.set_actor_hidden_in_game(True)
                a.static_mesh_component.set_visibility(False)
        assert levels.save_current_level()
        u.log("MOUNTAIN_SURFACE_SAVED "+key+" "+mat.get_path_name())
    for key in mountains:
        assert levels.load_level("/Game/DustCircuit/Districts/Royale/"+key)
        items=actors.get_all_level_actors()
        terrain=next(a for a in items if a.actor_has_tag("PrimaryRoad"))
        ribbon=next(a for a in items if a.get_actor_label()=="Gravel trails")
        assert terrain.static_mesh_component.get_material(0).get_name()=="MI_MountainSurface_"+key
        assert not ribbon.static_mesh_component.is_visible()
        u.log("MOUNTAIN_SURFACE_RELOADED "+key)




if __name__=="__main__":
    install()
