from build_toon import *
mat=ue.load_asset('/Game/VRL/M_VRLBodySkin')
node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
shader=Path(__file__).resolve().parents[2]/'Shaders/BodySkin.ush'
code=node.get_editor_property('code').split('// Unity Toon 7')[0]+shader.read_text(encoding='utf-8-sig')
extend_eyes(mat,node)
extend_angle(mat,node)
extend_bangs(mat,node)
extend_live(mat,node)
node.set_editor_property('code',code)
M.recompile_material(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert 'FringeEnabled' in map(str,M.get_scalar_parameter_names(mat))
assert 'SocketAngle' in map(str,M.get_scalar_parameter_names(mat))
assert 'SocketColor' in map(str,M.get_vector_parameter_names(mat))
assert A.save_loaded_asset(mat,False)
ue.log('VRLF Socket graph saved')

