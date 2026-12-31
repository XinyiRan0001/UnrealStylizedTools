import unreal as u
m=u.MaterialEditingLibrary
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
actor=sub.spawn_actor_from_object(u.load_asset('/Engine/BasicShapes/Cube'),u.Vector(0,0,0),transient=True)
comp=actor.get_component_by_class(u.StaticMeshComponent)
assets=u.AssetRegistryHelpers.get_asset_registry().get_assets_by_path('/Game/Character',recursive=True)
sources=[a.get_asset() for a in assets if str(a.asset_class_path.asset_name)=='MaterialInstanceConstant']
assert sources
for src in sources:
    comp.set_material(0,src)
    sub.set_selected_level_actors([actor])
    tabs.spawn_registered_tab_by_id('VRLStylizedTools')
    dst=comp.get_material(0)
    u.log('VRLC '+src.get_name()+' -> '+dst.get_name())
    assert dst!=src and dst.get_base_material().get_name()=='M_VRLToon_Auto'
    assert m.get_material_instance_texture_parameter_value(src,'BaseColorTexture')==m.get_material_instance_texture_parameter_value(dst,'Albedo')
    assert m.get_material_instance_vector_parameter_value(src,'BaseColorFactor')==m.get_material_instance_vector_parameter_value(dst,'BaseTint')
    tabs.close_tab_by_id('VRLStylizedTools')
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
src=u.MaterialLibrary.create_dynamic_material_instance(world,sources[0])
color=u.LinearColor(0.25,0.5,0.75,0.8)
src.set_vector_parameter_value("BaseColorFactor",color)
comp.set_material(0,src)
sub.set_selected_level_actors([actor])
tabs.spawn_registered_tab_by_id("VRLStylizedTools")
dst=comp.get_material(0)
assert m.get_material_instance_vector_parameter_value(dst,"BaseTint")==color
tabs.close_tab_by_id("VRLStylizedTools")
dyn=u.MaterialLibrary.create_dynamic_material_instance(world,u.load_asset('/VRLStylized/Core/MI_VRLToon_Auto'))
dyn.set_vector_parameter_value("BaseTint",color)
dyn.set_scalar_parameter_value("Threshold",-2.0)
rt=u.RenderingLibrary.create_render_target2d(world,32,32)
u.RenderingLibrary.draw_material_to_render_target(world,rt,dyn)
pixel=u.RenderingLibrary.read_render_target_raw_pixel(world,rt,16,16)
u.log('VRLC tint pixel '+str(pixel))
assert max(abs(pixel.r-0.25),abs(pixel.g-0.5),abs(pixel.b-0.75))<0.01
u.log('VRLC PASS')
