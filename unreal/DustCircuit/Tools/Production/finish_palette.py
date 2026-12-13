"""Material expressions for the game's fictional roof gear. UV0 indexes the colour blocks."""
enamel_code="""
float luminance=dot(Ink,float3(.21,.72,.07));
float saturated=saturate((max(max(Ink.r,Ink.g),Ink.b)-min(min(Ink.r,Ink.g),Ink.b))*2.4);
float warm=smoothstep(.06,.31,Ink.r-Ink.b);
float red=smoothstep(.17,.59,Ink.r-Ink.g);
float3 steel=lerp(float3(.018,.021,.023),float3(.115,.144,.154),sqrt(luminance));
float3 enamel=lerp(steel,float3(.225,.131,.048)*(.42+luminance),warm);
enamel=lerp(enamel,float3(.33,.044,.012)*(.35+luminance),red);
float3 base=lerp(Ink*.48,enamel,saturated);
float brushed=clamp(.75+.45*Finish.r+.18*(Finish.g-.5),.7,1.24);
return lerp(base*brushed,float3(.31,.298,.241),Finish.b*.32);
"""
rough_code="return clamp(Base*.84+.15*(Finish.g-.5)+.19*Finish.b,.30,.74);"
metal_code="return saturate(.16+Base*.78+Finish.b*.26);"

if __name__=='__main__':
    import unreal as u
    lib=u.EditorAssetLibrary
    mat=lib.load_asset('/Game/DustCircuit/Armory/M_ArmoryFinish')
    edit=u.MaterialEditingLibrary
    prop=u.MaterialProperty
    for channel,code in [(prop.MP_BASE_COLOR,enamel_code),(prop.MP_ROUGHNESS,rough_code),(prop.MP_METALLIC,metal_code)]:
        stage=edit.get_material_property_input_node(mat,channel)
        assert isinstance(stage,u.MaterialExpressionCustom),channel
        stage.modify()
        stage.set_editor_property('code',code)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    u.log('PALETTE_COMPLETE')
