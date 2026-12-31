import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
center=u.Vector(0,0,8500)
sphere=sub.spawn_actor_from_class(u.StaticMeshActor,center,transient=True)
mesh=sphere.get_component_by_class(u.StaticMeshComponent)
mesh.set_static_mesh(u.load_asset('/Engine/BasicShapes/Sphere'))
skin=u.load_asset('/Game/VRL/Instances/MI_Toon_Cloth')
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
dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.2,.4,1))
dyn.set_vector_parameter_value('ClothTint',u.LinearColor(1,1,1,1))
def fabric(s,g,r,a):
    return dict(ClothSheen=s,ClothGloss=g,ClothRoughness=r,ClothStretch=a)
settings=[dict(ClothEnabled=0,HairEnabled=0,MatCapEnabled=0,StylizedSpecular=0,SpecularStrength=1,SpecularPower=12),
          dict(ClothEnabled=1,ClothAngle=0,**fabric(.22,.065,.85,.05)),
          fabric(.32,.68,.36,.96),dict(ClothAngle=90),fabric(.95,.035,.95,0),
          dict(StylizedSpecular=1,SpecIntensity=1.5,SpecSize=.5),dict(ClothEnabled=0),
          dict(ClothEnabled=1),dict(HairEnabled=1),dict(ClothEnabled=0),
          dict(HairEnabled=0,StylizedSpecular=0,ClothEnabled=1),dict(MatCapEnabled=1)]
frames=0
samples=[]
def tick(dt):
    global frames
    frames+=1
    if frames<220:
        if frames%10==0:capture.capture_scene()
        if frames==190:u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
        return
    if (frames-220)%7:return
    i=(frames-220)//7
    try:
        if i:
            capture.capture_scene()
            raw=[r.read_render_target_raw_pixel(w,rt,x,y,False) for x in range(72,185,4) for y in range(72,185,4)]
            samples.append([p.r if p.a<.01 else 0 for p in raw])
            u.log('VRLCloth data '+str((i,max(samples[-1]),sum(samples[-1]))))
        if i<len(settings):
            if i==7:dyn.set_texture_parameter_value('ClothMask',u.load_asset('/VRLStylized/Core/T_HairNeutral'))
            for k,v in settings[i].items():dyn.set_scalar_parameter_value(k,v)
        else:
            def diff(a,b):return max(abs(x-y) for x,y in zip(samples[a],samples[b]))
            deltas=[diff(a,b) for a,b in [(0,1),(1,2),(2,3),(3,4),(4,5),(5,6),(8,9),(10,11)]]
            u.log('VRLCloth differences '+str(deltas))
            assert min(deltas[:4])>.01 and deltas[4]<.003 and deltas[5]>.01 and deltas[6]<.003 and deltas[7]>.01
            for i0,i1,mid in [(6,5,7),(0,4,10)]:
                error=max(abs(a+(b-a)*128/255-c) for a,b,c in zip(samples[i0],samples[i1],samples[mid]))
                u.log('VRLCloth blend error '+str(error))
                assert error<.006
            u.log('VRLCloth GPU PASS')
    finally:
        if i>=len(settings):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
