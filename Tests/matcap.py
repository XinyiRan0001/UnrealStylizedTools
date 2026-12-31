import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
parts=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]

hair=next(a for a in parts if 'fronthair' in a.get_actor_label().lower() or 'fronthair' in a.get_component_by_class(u.SkeletalMeshComponent).get_skeletal_mesh_asset().get_name().lower())

mesh=hair.get_component_by_class(u.SkeletalMeshComponent)
skin=u.load_asset('/Game/VRL/Instances/MI_Toon_Hair')
u.log('VRLCap original '+str(mesh.get_material(0)))
if not isinstance(mesh.get_material(0),u.MaterialInstanceConstant) or 'MatCapEnabled' not in map(str,u.MaterialEditingLibrary.get_scalar_parameter_names(mesh.get_material(0).get_base_material())):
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
rt=r.create_render_target2d(w,256,256,u.TextureRenderTargetFormat.RTF_RGBA16F)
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
assert 'Satin' in dyn.get_texture_parameter_value('MatCapMap').get_name()
dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.15,.5,1))
frames=0
samples=[]
settings=[dict(MatCapEnabled=0,HairEnabled=0,MatCapIntensity=1,MatCapBlend=0),
    dict(MatCapEnabled=1),dict(MatCapBlend=1),dict(MatCapBlend=2),
    dict(MatCapRotation=90),dict(MatCapRotation=0),dict(),dict(MatCapBlend=0),
    dict(MatCapIntensity=0),dict(MatCapIntensity=1,HairEnabled=1,HairRing=.7,HairRingWidth=.22),
    dict(HairEnabled=0),dict(),dict()]
def tick(dt):
    global frames
    frames+=1
    if frames<45 or (frames-45)%6:return
    i=(frames-45)//6
    try:
        if i:
            capture.capture_scene()
            raw=[r.read_render_target_raw_pixel(w,rt,x,y,False) for x in range(86,171,3) for y in range(65,161,3)]
            samples.append([p.r if p.a<.01 else 0 for p in raw])
        if i<len(settings):
            if i in (5,6):
                dyn.set_texture_parameter_value('MatCapMap',u.load_asset('/VRLStylized/Core/T_MatCap'+('Pearl' if i==5 else 'Steel')))
            if i==11:dyn.set_texture_parameter_value('MatCapMask',u.load_asset('/VRLStylized/Core/T_HairNeutral'))
            if i==12:dyn.set_vector_parameter_value('MatCapTint',u.LinearColor(0,1,1,1))
            for k,v in settings[i].items():dyn.set_scalar_parameter_value(k,v)
        else:
            def diff(a,b):return sum(abs(x-y)>.01 for x,y in zip(samples[a],samples[b]))
            changes=[diff(a,b) for a,b in [(0,1),(0,2),(3,4),(3,5),(5,6),(9,10),(10,11),(0,8),(0,12)]]
            u.log('VRLCap changed pixels '+str(changes)+' peak '+str(max(samples[10])))
            assert min(changes[:-2])>0 and changes[-2:]==[0,0]
            for base,add,mul,cap in zip(*samples[:4]):
                assert abs(base+cap-add)<.004 and abs(base*cap-mul)<.004
            for base,full,half in zip(samples[0],samples[10],samples[11]):
                assert abs(base+(full-base)*128/255-half)<.005,(base,full,half)
            u.log('VRLCap PASS')
    finally:
        if i>=len(settings):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
