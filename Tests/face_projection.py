"""Run via -VRLFaceTest -ExecutePythonScript with the two local sample levels. Add -VRLAnatomyTest for curve baking. Never save."""
import unreal as u

level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
tabs = u.get_editor_subsystem(u.EditorUtilitySubsystem)
m = u.MaterialEditingLibrary


def measure(path, label, index):
    assert level.load_level(path)
    actor = next(a for a in actors.get_all_level_actors()
                 if a.get_actor_label().startswith(label))
    comp = actor.get_component_by_class(u.SkeletalMeshComponent)
    skin = u.load_asset('/VRLStylized/Core/MI_VRLBodySkin')
    instance = u.MaterialInstanceConstant()
    m.set_material_instance_parent(instance, skin)
    comp.set_material(index, instance)
    if tabs.does_tab_exist('VRLStylizedTools'):
        tabs.close_tab_by_id('VRLStylizedTools')
    actors.set_selected_level_actors([actor])
    # A failed fit must leave the sentinel untouched.
    m.set_material_instance_scalar_parameter_value(instance, 'FaceWidth', 13.9)
    m.set_material_instance_scalar_parameter_value(instance, 'VerticalInfluence', .24)
    tabs.spawn_registered_tab_by_id('VRLStylizedTools')
    try:
        assert abs(m.get_material_instance_scalar_parameter_value(instance, 'VerticalInfluence') - .24) < .001
        values = [m.get_material_instance_scalar_parameter_value(instance, name)
                  for name in ('FaceWidth', 'FaceHeight', 'FaceShiftX', 'FaceShiftY', 'FaceDepth')]
        u.log('Face fit ' + label + ' ' + str(values))
        assert .8 < values[0] < 13.8 and .5 < values[1] <= 14, values
        assert all(abs(v) <= 3 for v in values[2:]), values
        if '-VRLAnatomyTest' in u.SystemLibrary.get_command_line():
            tex = m.get_material_instance_texture_parameter_value(instance, 'ProjectedSDF')
            assert tex and tex.get_path_name().startswith('/Engine/Transient'), tex
            curve = u.EditorAssetLibrary.get_metadata_tag(tex, 'VRL.FaceBoundary.v1')
            points = [[float(v) for v in row.split(',')] for row in curve.split(';') if row]
            assert len(points) == 9 and all(a[0] < b[0] for a, b in zip(points, points[1:])), points
            assert all(0 <= x <= 1 and 0 <= y <= 1 for x, y, slope in points)
            curves.append(curve)
        return values
    finally:
        tabs.close_tab_by_id('VRLStylizedTools')


curves = []
merged = measure('/Game/NewMap', 'head_', 0)
separate = measure('/Game/VRoidTest/VRoidStylized', 'VRoid_Face', 3)
assert separate[0] > 6 and separate[1] > 6, separate
assert merged[0] < separate[0] and merged[1] < separate[1], merged
if curves:
    assert len(set(curves)) == 2
u.log('Face fit PASS')
