import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
parts=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]

hair=next(a for a in parts if 'fronthair' in a.get_actor_label().lower() or 'fronthair' in a.get_component_by_class(u.SkeletalMeshComponent).get_skeletal_mesh_asset().get_name().lower())

mesh=hair.get_component_by_class(u.SkeletalMeshComponent)
skin=u.load_asset('/Game/VRL/Instances/MI_Toon_Hair')
u.log('VRLHair original '+str(mesh.get_material(0)))
if not isinstance(mesh.get_material(0),u.MaterialInstanceConstant) or 'HairEnabled' not in map(str,u.MaterialEditingLibrary.get_scalar_parameter_names(mesh.get_material(0).get_base_material())):
    mesh.set_material(0,skin)
skin=mesh.get_material(0)
sub.set_selected_level_actors([hair])
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
if tabs.does_tab_exist('VRLStylizedTools'):
    tabs.close_tab_by_id('VRLStylizedTools')
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary
center=(mesh.get_socket_location('Eye_L')+mesh.get_socket_location('Eye_R'))*.5
cam=sub.spawn_actor_from_class(u.SceneCapture2D,center+u.Vector(64,0,10),u.Rotator(0,0,180),transient=True)
capture=cam.get_component_by_class(u.SceneCaptureComponent2D)
rt=r.create_render_target2d(w,256,256)
capture.set_editor_property('texture_target',rt)
capture.set_editor_property('capture_every_frame',False)
capture.set_editor_property('capture_source',u.SceneCaptureSource.SCS_SCENE_COLOR_HDR)
capture.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
capture.show_only_actor_components(hair)
capture.set_editor_property('show_flag_settings',[u.EngineShowFlagsSetting(show_flag_name=k,enabled=False) for k in ('Atmosphere','Fog','Cloud','SkyLighting','TemporalAA','MotionBlur')])
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
mesh.set_overlay_material(None,True,0)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
flow=dyn.get_texture_parameter_value('HairFlow')
assert flow and 'T_HairFlow' in flow.get_name(),str(flow)
dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.15,.5,1))
frames=0
samples=[]
settings=[dict(HairEnabled=0,HairFlowStrength=0,HairSecondary=0,HairWidth=.18),dict(HairEnabled=1),
    dict(HairSecondary=1),dict(HairFlowStrength=1),dict(HairStrength=0,HairRing=.75,HairRingWidth=.22),
    dict(HairRingHeight=-.1),dict(HairEnabled=0),dict(HairEnabled=1,HairFollowSun=1),dict(HairFollowSun=0,HairRingHeight=.4)]
def tick(dt):
    global frames
    frames+=1
    if frames<65 or (frames-65)%7:return
    i=(frames-65)//7
    try:
        if i:
            capture.capture_scene()
            raw=[r.read_render_target_raw_pixel(w,rt,x,y) for x in range(86,171,3) for y in range(65,161,3)]
            data=[p.r if p.a<.01 else 0 for p in raw]
            u.log('VRLHair stats '+str((i,len([v for v in data if v>0]),max(data),sum(data),sum(v>.01 for v in data))))
            samples.append(data)
        if i<len(settings):
            if i==8:dyn.set_texture_parameter_value("HairMask",u.load_asset("/VRLStylized/Core/T_HairNeutral"))
            for k,v in settings[i].items():dyn.set_scalar_parameter_value(k,v)
        else:
            def count(a,b):return sum(abs(x-y)>.01 for x,y in zip(samples[a],samples[b]))
            counts=[count(a,b) for a,b in [(0,1),(1,2),(2,3),(0,4),(4,5),(0,6)]]
            u.log('VRLHair changed pixels '+str(counts))
            assert min(counts[:-1])>0 and counts[-1]==0
            assert count(5,7)>0 and count(4,8)>0
            u.log('VRLHair PASS')
    finally:
        if i>=len(settings):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
