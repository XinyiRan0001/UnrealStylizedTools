import unreal as ue

M = ue.MaterialEditingLibrary
R = ue.RenderingLibrary
mat = ue.load_asset('/VRLStylized/Core/M_VRLToon')
mi = ue.load_asset('/VRLStylized/Core/MI_VRLToon')
assert mi.get_editor_property('parent') == mat
assert mat.get_editor_property('shading_model') == ue.MaterialShadingModel.MSM_UNLIT
assert set(map(str,M.get_scalar_parameter_names(mat))) >= {'Threshold','Softness','FaceWeight','FaceOffset','VerticalInfluence'}
ue.log('VRL graph PASS')
world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
rt = R.create_render_target2d(world,32,32)
dyn = ue.MaterialLibrary.create_dynamic_material_instance(world,mi)
ue.SystemLibrary.execute_console_command(world,'AssetCompilingManager.FinishAll')
def sample(weight, direction, threshold):
    dyn.set_scalar_parameter_value('FaceWeight',weight)
    dyn.set_scalar_parameter_value('Threshold',threshold)
    dyn.set_vector_parameter_value('LightWS',ue.LinearColor(direction,0,0,1))
    R.draw_material_to_render_target(world,rt,dyn)
    c = R.read_render_target_raw_pixel(world,rt,16,16)
    ue.log('VRL pixel %s %s %s = %s' % (weight,direction,threshold,c))
    return c.g
for weight in (0,1):
    bright = sample(weight,1,-2)
    dark = sample(weight,-1,2)
    assert bright > 0.9 and abs(dark-0.34)<0.04
ue.log('VRL pixels PASS')
