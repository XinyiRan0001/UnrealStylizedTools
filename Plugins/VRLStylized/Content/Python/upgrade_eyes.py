from build_toon import *
mat=ue.load_asset('/VRLStylized/Core/M_VRLBodySkin')
node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
shader=Path(__file__).resolve().parents[2]/'Shaders/BodySkin.ush'
code=node.get_editor_property('code').split('// Unity Toon 7')[0]+shader.read_text(encoding='utf-8-sig')
extend_eyes(mat,node)
extend_angle(mat,node)
extend_bangs(mat,node)
extend_live(mat,node)
# Drop the old face-only overrides without rebuilding unrelated material inputs.
obsolete={'FaceBoundaryStrength','FaceBoundaryWidth','FaceScatterStrength','FaceRampInfluence'}
pins=list(node.get_editor_property('inputs'))
shared=[pin for pin in pins if str(pin.get_editor_property('input_name')) not in obsolete]
if len(shared)!=len(pins):
    node.set_editor_property('inputs',shared)
node.set_editor_property('code',code)
extend_surface(mat,node)
M.recompile_material(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert {'LineWidth','LineOpacity','Scatter','RampStrength'} <= set(map(str,M.get_scalar_parameter_names(mat)))
assert 'FringeEnabled' in map(str,M.get_scalar_parameter_names(mat))
assert 'SocketAngle' in map(str,M.get_scalar_parameter_names(mat))
assert 'SocketColor' in map(str,M.get_vector_parameter_names(mat))
assert A.save_loaded_asset(mat,False)
ue.log('VRLF Socket graph saved')

