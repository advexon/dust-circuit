"""Build the forest floor and distant mountain meshes before planting the districts."""
from pathlib import Path
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
import skyline_kit, meadow_kit
from author_world_finish import art, lib, edit

def instancing(meshes):
    seen=set()
    for m in meshes:
        for i in range(len(m.static_materials)):
            mat=m.get_material(i)
            while isinstance(mat,u.MaterialInstance):
                mat=mat.get_editor_property('parent')
            if not mat or mat.get_name() in seen:continue
            seen.add(mat.get_name())
            if not mat.get_path_name().startswith('/Game/'):continue
            if not mat.get_editor_property('used_with_instanced_static_meshes'):
                edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
                assert lib.save_loaded_asset(mat,False)
            assert mat.get_editor_property('used_with_instanced_static_meshes'),mat.get_name()
            u.log('CAN_INSTANCE '+mat.get_name())

if __name__=='__main__':
    bank=meadow_kit.bake()
    skyline_kit.bake()
    instancing(bank.values())
    u.log('HABITAT_READY')
