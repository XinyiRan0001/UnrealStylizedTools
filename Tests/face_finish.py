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
mesh.set_overlay_material(None,True,0)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
dyn.set_vector_parameter_value('LightWS',u.LinearColor(.01,-.675,.555,1))
dyn.set_scalar_parameter_value('FringeEnabled',0)
for key in ('FaceSoftness','Softness'):
    dyn.set_scalar_parameter_value(key,.115)
dyn.set_scalar_parameter_value('LineWidth',0.)
dyn.set_scalar_parameter_value('LineOpacity',1.)
dyn.set_scalar_parameter_value('RampStrength',1.)
dyn.set_scalar_parameter_value('Scatter',.25)
frames=0
results=[]
def tick(dt):
    global frames
    frames+=1
    if frames<18 or (frames-18)%7:return
    i=(frames-18)//7
    try:
        if i:
            capture.capture_scene()
            pts=[r.read_render_target_raw_pixel(w,rt,x,y).r for y in range(80,212,4) for x in range(100,157,4)]
            results.append(pts)
        if i==0:mesh.set_custom_primitive_data_float(31,9307)
        if i==1:mesh.set_custom_primitive_data_float(31,9305)
        if i==2:dyn.set_scalar_parameter_value('LineWidth',8.)
        if i==3:
            mesh.set_custom_primitive_data_float(31,0)
            dyn.set_scalar_parameter_value('LineWidth',0.)
        if i==4:dyn.set_scalar_parameter_value('RampStrength',0.)
        if i==5:dyn.set_scalar_parameter_value('Scatter',0.)
        if i==6:
            region,off,on,full,no_ramp,no_scatter=results
            face=[j for j,v in enumerate(region) if v>.999 and j<225]
            body=[j for j,v in enumerate(region) if v<.001 and j>=375]
            for name,area in [('face',face),('body',body)]:
                changes=[max(abs(a[j]-b[j]) for j in area) for a,b in
                         [(off,on),(full,no_ramp),(no_ramp,no_scatter)]]
                u.log('VRLFinish '+name+' '+str(changes))
                assert len(area)>10 and changes[0]>.05 and min(changes[1:])>.002
            u.log('VRLFinish PASS')
    finally:
        if i>=6:
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
