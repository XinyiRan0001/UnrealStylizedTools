import unreal as ue
sub=ue.get_editor_subsystem(ue.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,ue.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
root=head.get_attach_parent_actor()
comp=head.get_component_by_class(ue.SkeletalMeshComponent)
skin=ue.load_asset('/Game/VRL/Instances/MI_Skin_MI_Toon_Body')
assert skin
comp.set_material(0,skin)
sub.set_selected_level_actors([root])
tabs=ue.get_editor_subsystem(ue.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
tabs.close_tab_by_id('VRLStylizedTools')
