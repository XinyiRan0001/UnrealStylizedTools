import unreal as ue
sub = ue.get_editor_subsystem(ue.EditorActorSubsystem)
tabs = ue.get_editor_subsystem(ue.EditorUtilitySubsystem)
actors = sub.get_all_level_actors()
child = next(a for a in actors if a.get_actor_label().startswith("head_") and isinstance(a,ue.SkeletalMeshActor))
parent = child.get_attach_parent_actor()
assert parent
for actor in (child,parent):
    ue.log("VRL selection fixture: "+actor.get_actor_label())
    sub.set_selected_level_actors([actor])
    tabs.spawn_registered_tab_by_id('VRLStylizedTools')
    assert tabs.does_tab_exist('VRLStylizedTools')
    tabs.close_tab_by_id('VRLStylizedTools')

