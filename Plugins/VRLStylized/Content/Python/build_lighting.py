# Upgrade the three existing masters without resetting instance overrides.
from build_toon import *
lighting_collection()
ue.log('VRLLight collection ready')
mats=[]
for name in ('M_VRLToon','M_VRLToon_Auto','M_VRLBodySkin'):
    mat=ue.load_asset(folder+'/'+name)
    node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
    extend_surface(mat,node)
    M.recompile_material(mat)
    mats.append(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
for mat in mats:
    assert A.save_loaded_asset(mat,False)
    ue.log('VRLLight saved '+mat.get_name())
