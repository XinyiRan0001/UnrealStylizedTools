import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
center=u.Vector(0,0,8500)
sphere=sub.spawn_actor_from_class(u.StaticMeshActor,center,transient=True)
mesh=sphere.get_component_by_class(u.StaticMeshComponent)
mesh.set_static_mesh(u.load_asset('/Engine/BasicShapes/Sphere'))
skin=u.load_asset('/Game/VRL/Instances/MI_Toon_Hair')
mesh.set_material(0,skin)
sub.set_selected_level_actors([sphere])
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
if tabs.does_tab_exist('VRLStylizedTools'):
    tabs.close_tab_by_id('VRLStylizedTools')
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary

cam=sub.spawn_actor_from_class(u.SceneCapture2D,center+u.Vector(120,0,0),u.Rotator(0,0,180),transient=True)
capture=cam.get_component_by_class(u.SceneCaptureComponent2D)
rt=r.create_render_target2d(w,256,256,u.TextureRenderTargetFormat.RTF_RGBA16F)
capture.set_editor_property('texture_target',rt)
capture.set_editor_property('capture_every_frame',False)
capture.set_editor_property('capture_source',u.SceneCaptureSource.SCS_SCENE_COLOR_HDR)
capture.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
capture.show_only_actor_components(sphere)
capture.set_editor_property('show_flag_settings',[u.EngineShowFlagsSetting(show_flag_name=k,enabled=False) for k in ('Atmosphere','Fog','Cloud','SkyLighting','TemporalAA','MotionBlur')])
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
mesh.set_overlay_material(None,True,0)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
assert abs(dyn.get_scalar_parameter_value('SpecIntensity')-1.1)<.001
assert abs(dyn.get_scalar_parameter_value('SpecSize')-.24)<.001
assert abs(dyn.get_scalar_parameter_value('SpecFeather')-.08)<.001
dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,0,.15,1))
frames=0
samples=[]
settings=[dict(StylizedSpecular=0,MatCapEnabled=0,HairEnabled=0,SpecFollowSun=0),
          dict(StylizedSpecular=1),dict(SpecSize=.48),dict(SpecFeather=.85),dict(),
          dict(SpecIntensity=0),dict(SpecIntensity=1.1,HairEnabled=1,HairRing=.5),
          dict(StylizedSpecular=0),dict(HairEnabled=0,MatCapEnabled=1,MatCapIntensity=.55),
          dict(StylizedSpecular=1),dict(SpecFollowSun=1),dict(SpecFollowSun=0)]
def tick(dt):
    global frames
    frames+=1
    if frames<160:
        if frames%10==0:capture.capture_scene()
        if frames==140:u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
        return
    if (frames-160)%6:return
    i=(frames-160)//6
    try:
        if i:
            capture.capture_scene()
            raw=[r.read_render_target_raw_pixel(w,rt,x,y,False) for x in range(80,177,4) for y in range(80,177,4)]
            samples.append([p.r if p.a<.01 else 0 for p in raw])
            u.log('VRLSpec data '+str((i,max(samples[-1]),sum(samples[-1]))))
        if i<len(settings):
            if i==4:dyn.set_texture_parameter_value('SpecMask',u.load_asset('/VRLStylized/Core/T_HairNeutral'))
            if i==11:dyn.set_vector_parameter_value('SpecTint',u.LinearColor(0,1,1,1))
            for k,v in settings[i].items():dyn.set_scalar_parameter_value(k,v)
        else:
            def diff(a,b):return sum(abs(x-y)>.01 for x,y in zip(samples[a],samples[b]))
            results=[diff(a,b) for a,b in [(0,1),(0,2),(2,3),(0,5),(6,7),(8,9),(9,10),(8,11),(0,8)]]
            u.log('VRLSpec coverage '+str(results))
            assert results[1]>results[0]>0 and results[2]>0 and results[3:5]==[0,0]
            assert min(results[5:7])>0 and results[7]==0 and results[8]>0
            for base,full,half,cap,both in zip(samples[0],samples[3],samples[4],samples[8],samples[9]):
                assert abs(base+(full-base)*128/255-half)<.005
                assert abs((both-cap)-(half-base))<.005
            u.log('VRLSpec PASS')
    finally:
        if i>=len(settings):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
