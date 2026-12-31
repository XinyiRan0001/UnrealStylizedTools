"""Add directional shadow reception to the existing generated graphs."""
from build_toon import *
updated=[]
for name in ('M_VRLBodySkin','M_VRLToon','M_VRLToon_Auto'):
    mat=ue.load_asset(folder+'/'+name)
    n=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
    extend_cast(mat,n)
    code=n.get_editor_property('code')
    assert code.count('float castVisibility')==1 and code.count('CastDepth.Load')==1
    M.recompile_material(mat)
    updated.append(mat)
    ue.log('VRLCast connected '+name)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
for mat in updated:
    assert A.save_loaded_asset(mat,False)
    ue.log('VRLCast saved '+mat.get_name())
