import unreal as u
m=u.MaterialEditingLibrary
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
actor=sub.spawn_actor_from_object(u.load_asset('/Engine/BasicShapes/Cube'),u.Vector(0,0,0),transient=True)
comp=actor.get_component_by_class(u.StaticMeshComponent)

src=u.load_asset('/Game/VRL/Instances/MI_Toon_Body')
assert src
comp.set_material(0,src)
sub.set_selected_level_actors([actor])
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
dst=comp.get_material(0)
assert dst!=src and dst.get_base_material().get_name()=='M_VRLBodySkin'
for key,fn in [('Albedo',m.get_material_instance_texture_parameter_value),('BaseTint',m.get_material_instance_vector_parameter_value),('LightWS',m.get_material_instance_vector_parameter_value)]:
    assert fn(src,key)==fn(dst,key),key
for key,val in dict(Threshold=.46,Softness=.081,LineWidth=7.9,Transmission=1.3).items():
    assert abs(m.get_material_instance_scalar_parameter_value(dst,key)-val)<.001,key
u.log('VRLC Body conversion PASS')
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
dyn=u.MaterialLibrary.create_dynamic_material_instance(world,u.load_asset('/VRLStylized/Core/MI_VRLBodySkin'))
rt=u.RenderingLibrary.create_render_target2d(world,32,32)
u.SystemLibrary.execute_console_command(world,'AssetCompilingManager.FinishAll')
for k in ('Fill','Scatter','Transmission','LineWidth'):
    dyn.set_scalar_parameter_value(k,0)
for threshold in (-2,2):
    dyn.set_scalar_parameter_value('Threshold',threshold)
    u.RenderingLibrary.draw_material_to_render_target(world,rt,dyn)
    pixel=u.RenderingLibrary.read_render_target_raw_pixel(world,rt,16,16)
    u.log('VRLC Body pixel '+str(pixel))
    if threshold<0:
        assert abs(pixel.g-1)<.01
    else:
        assert .24<pixel.r<.34 and pixel.g<pixel.r<pixel.b
u.log('VRLC Body GPU PASS')
tabs.close_tab_by_id('VRLStylizedTools')
