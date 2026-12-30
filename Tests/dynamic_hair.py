import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
parts=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]
u.log('VRLBangs actors '+str([a.get_actor_label() for a in parts]))
hair=next(a for a in parts if 'fronthair' in a.get_actor_label().lower() or 'fronthair' in a.get_component_by_class(u.SkeletalMeshComponent).get_skeletal_mesh_asset().get_name().lower())

mesh=head.get_component_by_class(u.SkeletalMeshComponent)
skin=u.load_asset('/Game/VRL/Instances/MI_Skin_MI_Toon_Body')
mesh.set_material(0,skin)
sub.set_selected_level_actors([head])
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
if tabs.does_tab_exist('VRLStylizedTools'):
    tabs.close_tab_by_id('VRLStylizedTools')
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
capture.set_editor_property('show_flag_settings',[u.EngineShowFlagsSetting(show_flag_name=k,enabled=False) for k in ('Atmosphere','Fog','Cloud','SkyLighting','TemporalAA','MotionBlur','PostProcessing')])
capture.show_only_actor_components(head)
u.log('VRLBangs materials '+str(mesh.get_materials()))
for light in sub.get_all_level_actors():
 if isinstance(light,u.DirectionalLight):light.set_actor_rotation(u.Rotator(0,-30,180),False)
u.SystemLibrary.execute_console_command(w,'r.EyeAdaptationQuality 0')
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
mesh.set_overlay_material(None,True,0)
frame=next(c for c in head.get_components_by_class(u.ActorComponent) if 'VRLFaceFrame' in c.get_class().get_name())
assert frame.get_editor_property('dynamic_hair')
sun=sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(),transient=True)
sun.get_component_by_class(u.DirectionalLightComponent).set_intensity(0)
sun.set_actor_rotation(u.Rotator(0,-30,180),False)
frame.set_editor_property('follow_light',sun)
origin=hair.get_actor_location()
frames=0
samples=[]
cases=[(True,0),(True,8),(True,-8),(True,0),(False,8),(False,-8),(True,8)]
def tick(dt):
    global frames
    frames+=1
    if frames<18 or (frames-18)%8:return
    i=(frames-18)//8
    try:
        if i:
            capture.capture_scene()
            pts=set()
            for x in range(105,152,2):
                for y in range(72,99,2):
                    p=r.read_render_target_raw_pixel(w,rt,x,y)
                    if p.r>.3 and abs(p.r-p.g)<.002 and abs(p.r-p.b)<.002: pts.add((x,y))
            samples.append(pts)
            u.log('VRLBangs live '+str((cases[i-1],len(pts),sum(x for x,y in pts)/max(1,len(pts)),len(pts^samples[0]))))
        if i<len(cases):
            live,offset=cases[i]
            if frame.get_editor_property('dynamic_hair')!=live:frame.set_editor_property('dynamic_hair',live)
            hair.set_actor_location(origin+u.Vector(0,offset,0),False,True)
            mesh.set_custom_primitive_data_float(31,9312)
        else:
            a,b,c,d,e,f,g=samples
            assert 5<len(a)<330 and len(b^c)>20 and len(a^d)<6
            assert len(e)>5 and len(e^f)<6 and len(g^b)<6
            u.log('VRLBangs Dynamic PASS')
    finally:
        if i>=len(cases):
            hair.set_actor_location(origin,False,True)
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
