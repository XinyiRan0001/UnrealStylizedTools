"""Run only in a disposable blank host with -VRLBodyTest -VRLNavigationTest."""
import unreal as u
from pathlib import Path

lib = u.EditorAssetLibrary
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
tabs = u.get_editor_subsystem(u.EditorUtilitySubsystem)
m = u.MaterialEditingLibrary
world = '/Game/StandaloneCheck'
core = '/VRLStylized/Core/'
root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assert (root / 'Blank.uproject').exists() and not (root / 'Source').exists()
import runpy
runpy.run_path(str(Path(__file__).with_name('portable.py')))
saved = '/Game/Check/MI_Persist'
reopen = '-VRLReopen' in u.SystemLibrary.get_command_line()
if reopen:
    assert levels.load_level(world)
    actor = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'StandaloneSphere')
else:
    assert not lib.does_asset_exist(world) and not lib.does_asset_exist('/Game/Check/M_Probe') and not lib.does_asset_exist(saved)
    assert levels.new_level(world)
    mesh = u.load_asset('/Engine/BasicShapes/Sphere')
    actor = actors.spawn_actor_from_object(mesh, u.Vector(0, 0, 0))
    actor.set_actor_label('ConversionProbe')
comp = actor.get_component_by_class(u.StaticMeshComponent)
tools = u.AssetToolsHelpers.get_asset_tools()
if not reopen:
    mat = tools.create_asset('M_Probe','/Game/Check',u.Material,u.MaterialFactoryNew())
    tint = m.create_material_expression(mat,u.MaterialExpressionVectorParameter)
    tint.set_editor_property('parameter_name','BaseColor')
    tint.set_editor_property('default_value',u.LinearColor(0.23,0.42,0.67,1))
    assert m.connect_material_property(tint,'',u.MaterialProperty.MP_BASE_COLOR)
    m.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    comp.set_material(0,mat)
if tabs.does_tab_exist('VRLStylizedTools'):
    tabs.close_tab_by_id('VRLStylizedTools')
actors.set_selected_level_actors([actor])
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
inst = comp.get_material(0)
assert isinstance(inst,u.MaterialInstanceConstant),inst
assert inst.get_base_material().get_name() == 'M_VRLBodySkin'
color = m.get_material_instance_vector_parameter_value(inst,'BaseTint')
assert max(abs(color.r-.23),abs(color.g-.42),abs(color.b-.67)) < .001,str(color)
if not reopen:
    # The test hook creates a transient instance. Persist its measured tint separately.
    copy = tools.duplicate_asset('MI_Persist','/Game/Check',u.load_asset(core+'MI_VRLBodySkin'))
    assert copy
    m.set_material_instance_vector_parameter_value(copy,'BaseTint',color)
    assert lib.save_loaded_asset(copy,False)
    assert actors.destroy_actor(actor)
    sphere = actors.spawn_actor_from_object(mesh,u.Vector(0,0,0))
    sphere.set_actor_label('StandaloneSphere')
    sphere.get_component_by_class(u.StaticMeshComponent).set_material(0,copy)
    fx = actors.spawn_actor_from_class(u.VRLInnerOutline, u.Vector())
    tier = type(fx.get_editor_property("quality"))
    assert fx.get_editor_property("quality") == tier.HIGH
    for quality in (tier.LOW, tier.HIGH, tier.CINEMATIC, tier.MEDIUM):
        fx.set_editor_property("quality", quality)
        assert fx.get_editor_property("quality") == quality
    assert levels.save_current_level()
    u.log('Standalone conversion and save PASS')
else:
    assert inst == u.load_asset(saved)
    fx = next(a for a in actors.get_all_level_actors() if isinstance(a,u.VRLInnerOutline))
    quality = fx.get_editor_property("quality")
    assert quality == type(quality).MEDIUM
    u.log("VRL quality persistence PASS")
    u.log('Standalone reopen PASS')
