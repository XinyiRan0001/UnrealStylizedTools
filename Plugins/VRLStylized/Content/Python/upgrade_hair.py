from build_toon import *

materials=[]
for name in ('M_VRLToon_Auto','M_VRLToon','M_VRLBodySkin'):
    mat=ue.load_asset(folder+'/'+name)
    node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
    extend_surface(mat,node)
    M.recompile_material(mat)
    assert 'HairNormalSmooth' in map(str,M.get_scalar_parameter_names(mat))
    assert 'StylizedSpecular' in map(str,M.get_scalar_parameter_names(mat))
    assert 'SpecMask' in map(str,M.get_texture_parameter_names(mat))
    assert 'MatCapEnabled' in map(str,M.get_scalar_parameter_names(mat))
    assert 'MatCapMap' in map(str,M.get_texture_parameter_names(mat))
    assert 'HairRing' in map(str,M.get_scalar_parameter_names(mat))
    assert 'HairFlow' in map(str,M.get_texture_parameter_names(mat))
    materials.append(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
for mat in materials:
    assert A.save_loaded_asset(mat,False)
    ue.log('VRLSurface saved '+mat.get_name())
