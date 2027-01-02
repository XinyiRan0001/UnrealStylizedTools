"""Create a separate local test map. Never edit engine assets or the source map."""
import unreal as u
l=u.get_editor_subsystem(u.LevelEditorSubsystem)
lib=u.EditorAssetLibrary
a=u.get_editor_subsystem(u.EditorActorSubsystem)
m=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
assert l.load_level('/Game/VRoidTest/VRoidEyes')
actor=next(x for x in a.get_all_level_actors() if x.get_actor_label()=='VRoid_Face')
face=actor.get_component_by_class(u.SkeletalMeshComponent)
original=face.get_material(0)
assert 'FaceMouth' in original.get_name()
folder='/Game/VRoidTest/Regression'
chain=[]
while isinstance(original,u.MaterialInstanceConstant):
    chain.insert(0,original)
    original=original.get_editor_property('parent')
assert isinstance(original,u.Material)
u.log('Regression original '+str(original)+' morph='+str(original.get_editor_property('used_with_morph_targets')))
def dup(name,obj):
    assert not lib.does_asset_exist(folder+'/'+name)
    result=tools.duplicate_asset(name,folder,obj)
    assert result
    return result
parent=dup('M_Mouth',original)
parent.set_editor_property('used_with_morph_targets',True)
m.recompile_material(parent)
assert lib.save_loaded_asset(parent,False)
for i,src in enumerate(chain):
    copy=dup('MI_Mouth'+str(i),src)
    m.set_material_instance_parent(copy,parent)
    assert lib.save_loaded_asset(copy,False)
    parent=copy
face.set_material(0,parent)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert not lib.does_asset_exist(folder+'/ShippingFace')
assert u.EditorLoadingAndSavingUtils.save_map(world,folder+'/ShippingFace')
u.log('Regression fixture PASS')
