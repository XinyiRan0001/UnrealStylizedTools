from build_toon import *
mat=ue.load_asset('/VRLStylized/Core/M_VRLBodySkin')
node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
shader=Path(ue.Paths.project_plugins_dir())/'VRLStylized/Shaders/BodySkin.ush'
code=node.get_editor_property('code').split('// Unity Toon 7')[0]+shader.read_text(encoding='utf-8-sig')
extend_skin(mat,node)
node.set_editor_property('code',code)
extend_surface(mat,node)
M.recompile_material(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert 'SkinMode' in map(str,M.get_scalar_parameter_names(mat))
assert 'Albedo' in map(str,M.get_texture_parameter_names(mat))
assert A.save_loaded_asset(mat,False)
ue.log('VRLC Skin graph saved')
