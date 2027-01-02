import unreal as u
from pathlib import Path

reg=u.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous(['/VRLStylized/Core'],True)
items=reg.get_assets_by_path('/VRLStylized/Core',True)
manifest=Path(__file__).with_name('core_assets.txt')
expected=set(manifest.read_text(encoding='utf-8').splitlines())
actual={str(x.asset_name) for x in items}
assert expected and expected <= actual,sorted(expected-actual)
options=u.AssetRegistryDependencyOptions(include_hard_package_references=True,include_soft_package_references=True)
for x in items:
    assert x.get_asset(),str(x.package_name)
    refs=reg.get_dependencies(x.package_name,options)
    bad=[str(n) for n in refs if str(n).startswith('/Game/')]
    assert not bad,(str(x.package_name),bad)
u.log('VRLPortable PASS %d assets' % len(items))
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
u.log('VRLPortable panel PASS')
