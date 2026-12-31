import unreal as u
reg=u.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous(['/VRLStylized/Core'],True)
items=reg.get_assets_by_path('/VRLStylized/Core',True)
assert len(items)==31,len(items)
options=u.AssetRegistryDependencyOptions(include_hard_package_references=True,include_soft_package_references=True)
for x in items:
    assert x.get_asset(),str(x.package_name)
    refs=reg.get_dependencies(x.package_name,options)
    bad=[str(n) for n in refs if str(n).startswith('/Game/')]
    assert not bad,(str(x.package_name),bad)
u.log('VRLPortable PASS 31 assets')
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
u.log('VRLPortable panel PASS')
