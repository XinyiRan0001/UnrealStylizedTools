import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
mesh=head.get_component_by_class(u.SkeletalMeshComponent)
skin=u.load_asset('/Game/VRL/Instances/MI_Skin_MI_Toon_Body')
mesh.set_material(0,skin)
sub.set_selected_level_actors([head])
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary
center=(mesh.get_socket_location('Eye_L')+mesh.get_socket_location('Eye_R'))*.5
cam=sub.spawn_actor_from_class(u.SceneCapture2D,center+u.Vector(64,0,-10),u.Rotator(0,0,180),transient=True)
capture=cam.get_component_by_class(u.SceneCaptureComponent2D)
rt=r.create_render_target2d(w,256,256)
capture.set_editor_property('texture_target',rt)
capture.set_editor_property('capture_every_frame',False)
capture.set_editor_property('capture_source',u.SceneCaptureSource.SCS_SCENE_COLOR_HDR)
capture.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
capture.show_only_actor_components(head)
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
def sample():
    capture.capture_scene()
    return [round(r.read_render_target_raw_pixel(w,rt,x,y).r,3) for x,y in ((128,112),(115,124),(141,124),(128,180),(128,204))]
dyn=None
frames=0
def tick(dt):
    global frames,dyn,values,left
    frames+=1
    try:
        if frames==20:
            values=sample()
            u.log('VRLF coverage '+str(values))
            mesh.set_custom_primitive_data_float(31,9308)
            dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
            mesh.set_material(0,dyn)
            dyn.set_vector_parameter_value('LightWS',u.LinearColor(0,-1,0,1))
        if frames==32:
            left=sample()
            u.log('VRLF left '+str(left))
            dyn.set_vector_parameter_value('LightWS',u.LinearColor(0,1,0,1))
        if frames==44:
            result=sample()
            u.log('VRLF right '+str(result))
            assert min(values[:3])>.6 and max(values[3:])<.1
            assert (left[1]-left[2])*(result[1]-result[2])<-.1
            assert max(result[3:]+left[3:])<.1
            u.log('VRLF Face GPU PASS')
    finally:
        if frames>=44:
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)

