"""Game art for the four fictional roof packs.

The imported shells use the artist's original UV0. Bespoke fairings use
paint stored in their vertex colours. The two share a single material.
"""
enamel_code="""
float level=dot(Ink,float3(.21,.72,.07));
float3 graphite=lerp(float3(.011,.014,.018),float3(.139,.159,.173),sqrt(level));
float3 antique=lerp(graphite,float3(.29,.114,.032)*(.26+level),smoothstep(.11,.43,Ink.r-Ink.b));
float3 base=lerp(antique,Paint,step(1.,Surface.y));
float brushed=clamp(.98+1.79*(Finish.r-.5)+.37*(Finish.g-.5),.40,1.35);
float exposed=saturate(Finish.b*1.52+.33*smoothstep(.69,.82,Finish.r));
return lerp(base*brushed,float3(.295,.279,.233),exposed);
"""
rough_code="return clamp(Surface.x+.37*(Finish.g-.5)-.28*Finish.b,.25,.83);"
metal_code="return saturate(Surface.y-step(1.,Surface.y)+Finish.b*.83);"
glow_code="return Glow*float3(.28,.175,.086)*(1.-step(1.,Surface.y));"

if __name__=='__main__':
    import unreal as u
    lib=u.EditorAssetLibrary
    mat=lib.load_asset('/Game/DustCircuit/Armory/M_ArmoryFinish')
    edit=u.MaterialEditingLibrary
    prop=u.MaterialProperty
    layers=[(prop.MP_BASE_COLOR,enamel_code),(prop.MP_ROUGHNESS,rough_code),
            (prop.MP_METALLIC,metal_code),(prop.MP_EMISSIVE_COLOR,glow_code)]
    for channel,code in layers:
        stage=edit.get_material_property_input_node(mat,channel)
        assert isinstance(stage,u.MaterialExpressionCustom) and any(
            str(i.get_editor_property('input_name'))=='Surface' for i in stage.get_editor_property('inputs')
        ),"Reimport the models with Tools/import_vehicle_weapons.py before updating the palette."
    for channel,code in layers:
        stage=edit.get_material_property_input_node(mat,channel)
        stage.modify()
        stage.set_editor_property('code',code)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    u.log('PALETTE_COMPLETE')
