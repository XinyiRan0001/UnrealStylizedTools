import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
sub.set_selected_level_actors([head])
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
tabs.close_tab_by_id('VRLStylizedTools')
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary
sphere=sub.spawn_actor_from_object(u.load_asset('/Engine/BasicShapes/Sphere'),u.Vector(250,0,10000),transient=True)
mesh=sphere.get_component_by_class(u.StaticMeshComponent)
mesh.set_material(0,u.load_asset('/VRLStylized/Core/MI_VRLToon'))
cam=sub.spawn_actor_from_class(u.SceneCapture2D,u.Vector(0,0,10000),transient=True)
capture=cam.get_component_by_class(u.SceneCaptureComponent2D)
rt=r.create_render_target2d(w,256,256)
capture.set_editor_property('texture_target',rt)
capture.set_editor_property('capture_every_frame',False)
capture.set_editor_property('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
capture.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
capture.show_only_actor_components(sphere)
mat=u.load_asset('/VRLStylized/Core/M_VRLOutline')
u.log('VRLC pass '+str(mat.get_editor_property('translucency_pass')))
assert mat.get_editor_property('translucency_pass')==u.MaterialTranslucencyPass.MTP_BEFORE_DOF
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,mat)
dyn.set_vector_parameter_value('OutlineColor',u.LinearColor(1,0,0,1))
mesh.set_overlay_material(dyn,True,0)
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
def count(width):
    dyn.set_scalar_parameter_value('OutlineWidth',width)
    capture.capture_scene()
    colors=[r.read_render_target_raw_pixel(w,rt,i,128) for i in range(91,113)]
    n=sum(c.r>.08 and c.r>3*c.g for c in colors)
    u.log('VRLC outline pixels '+str(width)+' '+str(n))
    return n
def verify():
    a,b,c=count(0),count(1),count(4)
    assert a==0 and b>0 and c>b
    blocker=sub.spawn_actor_from_object(u.load_asset('/Engine/BasicShapes/Cube'),u.Vector(120,0,10000),transient=True)
    blocker.get_component_by_class(u.StaticMeshComponent).set_material(0,u.load_asset('/VRLStylized/Core/MI_VRLToon'))
    capture.show_only_actor_components(blocker)
    assert count(4)==0
    u.log('VRLC GPU PASS')
frames=0
def tick(dt):
    global frames
    frames+=1
    if frames<20: return
    u.unregister_slate_post_tick_callback(handle)
    try:
        verify()
    finally:
        u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)

