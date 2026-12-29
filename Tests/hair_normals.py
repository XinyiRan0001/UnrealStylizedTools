import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
parts=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]

actors=[next(a for a in parts if a.get_actor_label()==label) for label in ('frontHair','sideHair','bgHair')]
meshes=[a.get_component_by_class(u.SkeletalMeshComponent) for a in actors]
mesh=meshes[0]
skin=mesh.get_material(0)
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
for a,part in zip(actors,meshes):
    sub.set_selected_level_actors([a])
    if tabs.does_tab_exist('VRLStylizedTools'):tabs.close_tab_by_id('VRLStylizedTools')
    tabs.spawn_registered_tab_by_id('VRLStylizedTools')
    assert u.MaterialEditingLibrary.get_material_instance_scalar_parameter_value(part.get_material(0),'HairNormalSmooth')>0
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

capture.set_editor_property('show_flag_settings',[u.EngineShowFlagsSetting(show_flag_name=k,enabled=False) for k in ('Atmosphere','Fog','Cloud','SkyLighting','TemporalAA','MotionBlur')])
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
mesh.set_overlay_material(None,True,0)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
for m in meshes:m.set_material(0,dyn)
shadow=dyn.get_vector_parameter_value('ShadowTint')
dyn.set_scalar_parameter_value('StylizedSpecular',0)
dyn.set_scalar_parameter_value('MatCapBlend',0)
dyn.set_scalar_parameter_value('HairFollowSun',0)
dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.5,.6,1))
cases=[('texture',0,0,0),('base',0,0,0),('cap',0,1,0),('strands',1,0,0),('both',1,1,0),('smooth',1,1,.65),('full',1,1,1),('replace',1,1,0),('restore',1,1,0)]
samples=[]
frames=0
def tick(dt):
    global frames
    frames+=1
    if frames<50 or (frames-50)%5:return
    i=(frames-50)//5
    try:
        if i:
            row=[]
            for a in actors:
                capture.clear_show_only_components()
                capture.show_only_actor_components(a)
                capture.capture_scene()
                pix=[r.read_render_target_raw_pixel(w,rt,x,y,False) for x in range(84,175,4) for y in range(70,185,4)]
                values=[.2126*p.r+.7152*p.g+.0722*p.b for p in pix if p.a<.01]
                row.append(values)
            u.log('VRLNormal '+cases[i-1][0]+' '+str([(len(v),round(sum(v)/max(len(v),1),4)) for v in row]))
            samples.append(row)
        if i<len(cases):
            name,hair,cap,smooth=cases[i]
            dyn.set_scalar_parameter_value('MatCapBlend',2 if name=='replace' else 0)
            dyn.set_vector_parameter_value('ShadowTint',u.LinearColor(1,1,1,1) if name=='texture' else shadow)
            for k,v in dict(HairEnabled=hair,MatCapEnabled=cap,HairNormalSmooth=smooth).items():
                dyn.set_scalar_parameter_value(k,v)
        else:
            for j in range(len(actors)):
                assert len(samples[4][j])>5
                assert max(abs(x-y) for x,y in zip(samples[4][j],samples[5][j]))>.02
                assert samples[4][j]==samples[-1][j]
            u.log('VRLNormal PASS')
    finally:
        if i>=len(cases):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
