"""Rebuild the eight districts' surface graphs. Run bake_rally_lines.py first."""
from pathlib import Path
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0,str(project/'Tools/Production'))
from author_world_finish import Graph,art,asset,lib,edit,st,prop

def racing_line(key):
    name='T_RallyLine_'+key
    task=u.AssetImportTask()
    task.filename=str(project/'Saved/DistrictExpansion'/(name+'.png'))
    task.destination_path=art.rstrip('/')
    task.destination_name=name
    task.replace_existing=True
    task.automated=True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex=asset(art+name)
    tex.set_editor_property('srgb',False)
    tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    assert lib.save_loaded_asset(tex,False)

def course(name):
    circuit=name=='Road'
    root='/Game/DownloadedMaps/SmallCircuit/'
    grass=name in ('terrain','Infield')
    g=Graph(root+'M_Road' if circuit else art+'M_Course_'+name)
    grain=art+'T_MountainGrain'
    # Three different rotations avoid a single periodic gravel pattern.
    uv=g.uv('float2(P.x*.8-P.y*.6,P.x*.6+P.y*.8)/211.',-910)
    fine=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,-910,uv)
    medium=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,-640,g.uv('float2(P.y,-P.x)/847.',-640))
    broad=g.tex(grain,st.SAMPLERTYPE_LINEAR_COLOR,-370,g.uv('float2(P.x*.96-P.y*.28,P.x*.28+P.y*.96)/4680.',-370))
    terrain=g.tex(art+'T_cinder_color',st.SAMPLERTYPE_COLOR,-100,g.uv('P.xy/329.',-100))
    ins=[('F',fine,'RGB'),('M',medium,'RGB'),('B',broad,'RGB'),('Dirt',terrain,'RGB')]
    if grass:
        # Wet turf, dry meadow, sandy patches and grass roots use different
        # frequencies. Small pale highlights break up the lit foreground.
        color="""
float wet=saturate(.46+(B.g-.5)*2.47+(M.r-.5)*1.24+(F.g-.5)*.41);
float bare=smoothstep(.61,.89,B.r+(M.g-.5)*.87+(F.g-.5)*.54);
float grain=clamp(.99+1.18*(F.g-.5)+.74*(F.r-.5)+.46*(M.g-.5),.43,1.73);
float3 turf=lerp(float3(.206,.161,.068),float3(.034,.082,.019),wet);
turf=lerp(turf,float3(.092,.142,.043),.53*(1.-abs(2.*wet-1.)));
float3 soil=clamp(Dirt*float3(.84,.73,.58),.035,.48);
float3 mat=lerp(turf,soil,bare*.84);
return mat*grain*(.73+.55*M.r)*lerp(.67,1.34,saturate(B.g+.36*(F.r-.5)));
"""
        relief=g.tex(art+'T_cinder_normal',st.SAMPLERTYPE_NORMAL,175,g.uv('P.xy/329.',175))
        rough='return clamp(.82+.32*(M.g-.5)+.11*(F.g-.5),.61,.97);'
    else:
        key='SmallCircuit' if circuit else 'OsmicRally'
        span='60000.' if circuit else '80000.'
        guide=g.tex(art+'T_RallyLine_'+key,st.SAMPLERTYPE_MASKS,191,g.uv('P.xy/'+span+'+.5',191))
        ins.append(('Guide',guide,'R'))
        scan='port' if circuit else 'caldera'
        uv=g.uv('P.xy/372.',447)
        rock=g.tex(art+'T_'+scan+'_color',st.SAMPLERTYPE_COLOR,447,uv)
        relief=g.tex(art+'T_'+scan+'_normal',st.SAMPLERTYPE_NORMAL,720,uv)
        ins.append(('Rock',rock,'RGB'))
        wear="""
float d=Guide*24.+(B.r-.5)*1.13+(M.g-.5)*.56;
float rut=1.-smoothstep(.09,.55,min(abs(d-1.15),abs(d-3.34))+.16*(F.r-.5));
float dust=smoothstep(3.65,7.9,d+1.17*(M.r-.5)+.75*(F.r-.5));
float wear=rut*clamp(.88+.63*(M.r-.5)+.82*(B.g-.5),.17,1.);
float grit=clamp(.97+(F.r-.5)*.93+(M.g-.5)*.69+(F.g-.5)*.58,.45,1.61);
"""
        if circuit:
            original=g.tex(root+'T_Road',st.SAMPLERTYPE_COLOR,992)
            ins.append(('Original',original,'RGB'))
            color=wear+"""
float3 asphalt=lerp(Original,Rock*.68,.49)*(.79+.41*B.r);
float marking=smoothstep(.31,.60,max(Original.r,max(Original.g,Original.b)));
float3 road=lerp(asphalt,Original,marking);
return road*lerp(1.,grit,.42)*(1.-wear*.32)*(1.-.22*smoothstep(.48,.73,M.g+.33*(B.r-.5)));
"""
            rough=wear+'return clamp(.70+.27*(F.g-.5)-.23*wear-.31*smoothstep(.48,.73,M.g+.33*(B.r-.5)),.28,.93);'
        else:
            color=wear+"""
float3 compact=Rock*float3(.91,.74,.64);
float3 shoulder=Dirt*float3(.89,.77,.60);
float3 lane=lerp(compact,shoulder,.23+.49*dust);
float3 gritstrip=lerp(float3(1.03,.93,.84),float3(.61,.59,.57),wear);
float field=d+4.1*(M.g-.5)+2.7*(F.g-.5)+1.7*(B.r-.5);
float3 herb=lerp(float3(.124,.108,.044),float3(.042,.077,.022),saturate(B.g+M.g-.45));
float3 verge=lerp(lane*gritstrip,herb,.89*smoothstep(7.8,13.8,field));
return verge*grit*clamp(.92+(B.r-.5)*.82+.37*(M.r-.5),.64,1.29);
"""
            if name=='terraintransition':
                color=color.replace('.23+.49*dust','.63+.31*dust')
            rough=wear+'return clamp(.81+.24*(F.g-.5)-.24*wear+.07*dust,.49,.96);'
    g.put(g.custom(color,ins,3,-310,-310),prop.MP_BASE_COLOR)
    g.put(g.custom(rough,ins,1,-310,84),prop.MP_ROUGHNESS)
    g.put(g.custom("""
float2 q=float2(X,Y)*2.-1.;
return normalize(float3(float2(.8*q.x+.6*q.y,-.6*q.x+.8*q.y)*.62+Rock.xy*.76,1.));
""",[('X',fine,'B'),('Y',fine,'A'),('Rock',relief,'RGB')],3,-310,430),prop.MP_NORMAL)
    g.finish()

def courses():
    for key in ('SmallCircuit','OsmicRally'):
        racing_line(key)
    for name in ('terrain','terraintransition','track','Infield','Road'):
        course(name)

if __name__=='__main__':
    from author_world_finish import install
    install(ground_only=True)
    u.log('GROUND18_COMPLETE')
