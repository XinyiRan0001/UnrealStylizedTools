import unreal as ue
tabs = ue.get_editor_subsystem(ue.EditorUtilitySubsystem)
name = "VRLStylizedTools"
# UE 5.9 only returns true for registered Widget Blueprints.
tabs.spawn_registered_tab_by_id(name)
assert tabs.does_tab_exist(name), "No live VRL tab"
ue.log("VRL Slate tab PASS")
tabs.close_tab_by_id(name)
