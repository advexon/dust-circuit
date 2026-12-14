"""Build a moving, object-space finish on the existing paint and rubber shaders.

Run from Unreal's Python commandlet. The two original master graphs stay intact.
Only the offroad instances inherit the added road wear. Livery UVs, the original
normal and occlusion channels, and the lamp circuitry are preserved.
"""
import unreal as u

lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
P = u.MaterialProperty
stock = "/Game/Vehicles/OffroadCar/Materials/"
grid = "/Game/DustCircuit/Grid/"


def custom(mat, name, code, inputs, size, x, y):
    expr = edit.create_material_expression(mat, u.MaterialExpressionCustom, x, y)
    expr.set_editor_property("description", name)
    pins = []
    for label, _, _ in inputs:
        pin = u.CustomInput()
        pin.set_editor_property("input_name", label)
        pins.append(pin)
    expr.set_editor_property("inputs", pins)
    expr.set_editor_property("output_type", getattr(u.CustomMaterialOutputType, "CMOT_FLOAT" + str(size)))
    expr.set_editor_property("code", code)
    for label, source, output in inputs:
        assert edit.connect_material_expressions(source, output, expr, label), (name, label, output)
    return expr


def build(source, suffix, instances, wheel):
    destination = grid + "M_Rally" + suffix
    mat = (lib.load_asset(destination) if lib.does_asset_exist(destination)
           else lib.duplicate_asset(source, destination))
    assert mat, destination
    base = edit.get_material_property_input_node(mat, P.MP_BASE_COLOR)
    assert base
    key = "Rally " + suffix
    if not isinstance(base, u.MaterialExpressionCustom):
        world = edit.create_material_expression(mat, u.MaterialExpressionWorldPosition, -1820, 1800)
        local = edit.create_material_expression(mat, u.MaterialExpressionTransformPosition, -1580, 1800)
        local.set_editor_property("transform_source_type", u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
        local.set_editor_property("transform_type", u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
        assert edit.connect_material_expressions(world, "", local, "")
        loc = ("Loc", local, "")
        # Wrapped projection in centimetres keeps the grains attached to the body,
        # including spinning wheels. Both lookups use the same packed texture.
        tex = lib.load_asset("/Game/DustCircuit/Armory/T_WorkedMetal")
        assert tex
        samples = []
        for i, (name, scale) in enumerate((("Dust", 83.), ("Scuff", 21.))):
            y = 1750 + i*380
            projection = custom(mat, name + " UV", "return float2(Loc.x+.72*Loc.y, Loc.z-.61*Loc.y)/" + str(scale) + ";",
                                [loc], 2, -1320, y)
            grain = edit.create_material_expression(mat, u.MaterialExpressionTextureSample, -1090, y)
            grain.texture = tex
            grain.sampler_type = u.MaterialSamplerType.SAMPLERTYPE_MASKS
            assert edit.connect_material_expressions(projection, "", grain, "UVs")
            samples.append((name, grain, "RGB"))
        if wheel:
            bounds = lib.load_asset("/Game/Vehicles/OffroadCar/SM_Offroad_Tire").get_bounding_box()
            center = (bounds.min + bounds.max) * .5
            radius = (bounds.max.z - bounds.min.z) * .5
            assert 15 < radius < 90
            common = f"""
            float r=length(Loc.xz-float2({center.x:.5f},{center.z:.5f}))/{radius:.5f};
            float rubber=smoothstep(.485,.535,r);
            float road=smoothstep(.72,.995,r);
            float grime=saturate(.58+(Dust.r-.5)*2.1+(Scuff.g-.5)*.9);
            float coat=(.065+.18*rubber+.23*road)*grime;
            """
            color = """
            float3 surface=Paint.rgb*(1.2-.19*rubber+.43*(Scuff.r-.5));
            surface+=float3(.051,.048,.043)*(1.-rubber)*(.45+Scuff.r);
            float bead=1.-smoothstep(.007,.019,abs(r-.487));
            surface=lerp(surface,float3(.19,.165,.132)*(.54+Scuff.g),.58*bead);
            return lerp(surface,float3(.125,.099,.073)*(.46+Scuff.r),coat);
            """
            rough = "return clamp(Stock.r*.86+.045+.14*rubber+.12*coat+.14*(Scuff.g-.5),.27,.96);"
        else:
            common = """
            float spray=1.-smoothstep(27.,104.,Loc.z+31.*(Dust.r-.5)+12.*(Scuff.g-.5));
            float grime=saturate(.52+2.14*(Dust.r-.5)+.98*(Scuff.r-.5));
            float coat=(.04+.51*spray)*grime;
            """
            color = """
            float3 enamel=Paint.rgb*(.95+.48*(Dust.r-.5)+.33*(Scuff.r-.5));
            float grey=dot(enamel,float3(.213,.715,.072));
            enamel=lerp(enamel,grey.xxx,.11);
            float chip=smoothstep(.56,.91,Scuff.b)*(.12+.43*spray);
            enamel=lerp(enamel,float3(.35,.326,.27),chip);
            return lerp(enamel,float3(.14,.098,.067)*(.42+Scuff.r),coat);
            """
            rough = "return clamp(Stock.r*.89+.065+.29*coat+.30*(Scuff.g-.5)+.18*(Dust.g-.5),.2,.94);"
        for j, (prop, label, body, size) in enumerate(((P.MP_BASE_COLOR,"Paint",color,3),
                                                      (P.MP_ROUGHNESS,"Stock",rough,1))):
            original = edit.get_material_property_input_node(mat, prop)
            assert original, (suffix, label)
            output = edit.get_material_property_input_node_output_name(mat, prop)
            finish = custom(mat, key + " " + label, common + body, [loc, *samples, (label, original, output)],
                            size, -700, 1740+j*290)
            assert edit.connect_material_property(finish, "", prop)
        edit.recompile_material(mat)
        assert lib.save_loaded_asset(mat, False)
    else:
        assert base.get_editor_property("description") == key + " Paint"
    for name in instances:
        instance = lib.load_asset(stock + "MI_OffroadCar_" + name)
        if instance.get_editor_property("parent") == mat:
            continue
        before = edit.get_material_instance_texture_parameter_value(instance, "Base_Tex")
        edit.set_material_instance_parent(instance, mat)
        edit.update_material_instance(instance)
        assert edit.get_material_instance_texture_parameter_value(instance, "Base_Tex") == before
        assert lib.save_loaded_asset(instance, False)
    u.log("RALLY_FINISH_READY " + destination)


build("/Game/Vehicles/SportsCar/Materials/M_SportsCar", "Shell", ("Main", "Seats", "Suspension"), False)
build(stock + "M_OffroadCar_Wheel", "Wheels", ("Wheel",), True)
