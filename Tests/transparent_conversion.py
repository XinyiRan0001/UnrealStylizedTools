"""Run with -VRLConversionTest -ExecutePythonScript against the imported VRoid fixture."""
import unreal as u

m = u.MaterialEditingLibrary
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
tabs = u.get_editor_subsystem(u.EditorUtilitySubsystem)
for name in ('M_VRLToon_Auto', 'M_VRLBodySkin'):
    mat = u.load_asset('/VRLStylized/Core/' + name)
    opacity = m.get_material_property_input_node(mat, u.MaterialProperty.MP_OPACITY)
    assert isinstance(opacity, u.MaterialExpressionMultiply), name
    inputs = m.get_inputs_for_material_expression(mat, opacity)
    assert {str(x.get_editor_property('parameter_name')) for x in inputs} == {'Albedo', 'BaseTint'}

def overrides(mat):
    return mat.get_editor_property('base_property_overrides')

count = transparent = 0
for part in ('Body', 'Face', 'Hair'):
    mesh = u.load_asset('/Game/VRoidTest/test/SkeletalMeshes/' + part)
    for slot in mesh.materials:
        src = slot.material_interface
        proxy = actors.spawn_actor_from_object(u.load_asset('/Engine/BasicShapes/Cube'), u.Vector(), transient=True)
        comp = proxy.get_component_by_class(u.StaticMeshComponent)
        comp.set_material(0, src)
        actors.set_selected_level_actors([proxy])
        tabs.spawn_registered_tab_by_id('VRLStylizedTools')
        try:
            dst = comp.get_material(0)
            assert dst != src and dst.get_base_material().get_name() == 'M_VRLToon_Auto', src
            mode = overrides(dst).get_editor_property('blend_mode')
            assert mode == overrides(src).get_editor_property('blend_mode'), src
            tex = m.get_material_instance_texture_parameter_value(src, 'BaseColorTexture')
            assert tex and tex == m.get_material_instance_texture_parameter_value(dst, 'Albedo'), src
            assert m.get_material_instance_vector_parameter_value(src, 'BaseColorFactor') == m.get_material_instance_vector_parameter_value(dst, 'BaseTint'), src
            u.log('VRL conversion ' + src.get_name() + ' ' + str(mode))
            count += 1
            transparent += int(mode == u.BlendMode.BLEND_TRANSLUCENT)
        finally:
            tabs.close_tab_by_id('VRLStylizedTools')
            actors.destroy_actor(proxy)
assert (count, transparent) == (17, 5), (count, transparent)
u.log('VRL conversion PASS 17 slots including 5 translucent')
