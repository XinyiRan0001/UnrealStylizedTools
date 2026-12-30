"""Upgrade the Body Skin master in place, preserving material instance overrides."""
from build_toon import *
mat=ue.load_asset(folder+'/M_VRLBodySkin')
node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
if 'FringeBlend' not in map(str,M.get_scalar_parameter_names(mat)):
    for item in M.get_inputs_for_material_expression(mat,node):
        if isinstance(item,ue.MaterialExpressionScalarParameter) and str(item.get_editor_property('parameter_name'))=='FringeProtection':
            item.set_editor_property('default_value',.75)
extend_surface(mat,node)
code=node.get_editor_property('code')
assert code.count('float fringeWeight=')==1 and code.count('shaded*=fringeFactor;')==1
assert code.index('float fringeWeight=')<code.index('float3 palette=')<code.index('shaded*=fringeFactor;')
M.recompile_material(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert 'FringeBlend' in map(str,M.get_scalar_parameter_names(mat))
assert M.get_material_default_scalar_parameter_value(mat,'FringeBlend')==0
assert M.get_material_default_scalar_parameter_value(mat,'FringeProtection')==.75
assert A.save_loaded_asset(mat,False)
ue.log('VRLBlend saved Body Skin')
