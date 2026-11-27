"""Create a soft ambient contact material for grounded coach shadow patches."""
import unreal as u
folder="/Game/DustCircuit/Transit"
key="M_CV_TireContact"
lib=u.EditorAssetLibrary
if lib.does_asset_exist(folder+"/"+key):
    m=lib.load_asset(folder+"/"+key)
else:
    m=u.AssetToolsHelpers.get_asset_tools().create_asset(key,folder,u.Material,u.MaterialFactoryNew())
    m.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("used_with_instanced_static_meshes",True)
    m.set_editor_property("two_sided",False)
    edit=u.MaterialEditingLibrary
    def expr(kind,x,y):
        return edit.create_material_expression(m,kind,x,y)
    def link(a,b,dest=""):
        assert edit.connect_material_expressions(a,"",b,dest),dest
    uv=expr(u.MaterialExpressionTextureCoordinate,-1100,0)
    bias=expr(u.MaterialExpressionConstant2Vector,-1120,100)
    bias.r=.5;bias.g=.5
    centered=expr(u.MaterialExpressionSubtract,-900,0);link(uv,centered,"A");link(bias,centered,"B")
    rad=expr(u.MaterialExpressionDotProduct,-710,0);link(centered,rad,"A");link(centered,rad,"B")
    factor=expr(u.MaterialExpressionConstant,-710,115);factor.r=4.
    scale=expr(u.MaterialExpressionMultiply,-525,0);link(rad,scale,"A");link(factor,scale,"B")
    inv=expr(u.MaterialExpressionOneMinus,-375,0);link(scale,inv)
    sat=expr(u.MaterialExpressionSaturate,-210,0);link(inv,sat)
    exponent=expr(u.MaterialExpressionConstant,-215,135);exponent.r=2.5
    profile=expr(u.MaterialExpressionPower,-55,0);link(sat,profile,"Base");link(exponent,profile,"Exp")
    opacity=expr(u.MaterialExpressionPerInstanceCustomData,-390,240)  # Default slot 0 carries each patch's opacity.
    interp=expr(u.MaterialExpressionVertexInterpolator,-150,240);link(opacity,interp)
    result=expr(u.MaterialExpressionMultiply,110,0);link(profile,result,"A");link(interp,result,"B")
    assert edit.connect_material_property(result,"",u.MaterialProperty.MP_OPACITY)
    tint=expr(u.MaterialExpressionConstant3Vector,115,170);tint.constant=u.LinearColor(.007,.009,.012,1)
    assert edit.connect_material_property(tint,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
u.log("TRANSIT_CONTACT_MATERIAL_READY "+m.get_path_name())
