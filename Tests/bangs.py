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
capture.show_only_actor_components(head)
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
mesh.set_overlay_material(None,True,0)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
frame=next(c for c in head.get_components_by_class(u.ActorComponent) if 'VRLFaceFrame' in c.get_class().get_name())
sun=sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(),transient=True)
sun.get_component_by_class(u.DirectionalLightComponent).set_intensity(0)
frame.set_editor_property('follow_light',sun)
mask=dyn.get_texture_parameter_value('FringeMap')
u.log('VRLBangs mask '+mask.get_path_name())
assert 'T_BangsMask' in mask.get_path_name()
mesh.set_custom_primitive_data_float(31,9312)
frames=0
samples=[]
u.log('VRLBangs bones '+str([mesh.get_socket_location(x) for x in ['Eye_L','Eye_R','Head','Neck']])+str(frame.get_editor_property('flip_forward')))
cases=[(0,180),(-30,140),(-30,220),(-60,180),(0,0)]*2
def shadow_pixel(x,y):
    # Restrict to the forehead and monochrome debug output, excluding other slots.
    p=r.read_render_target_raw_pixel(w,rt,x,y)
    return p.r>.3 and abs(p.r-p.g)<.002 and abs(p.r-p.b)<.002
def tick(dt):
    global frames
    frames+=1
    if frames<20 or (frames-20)%7:return
    i=(frames-20)//7
    try:
        if i:
            capture.capture_scene()
            pts=[(x,y) for x in range(105,152,2) for y in range(72,99,2) if shadow_pixel(x,y)]
            info=[len(pts)]+[sum(p[j] for p in pts)/max(1,len(pts)) for j in (0,1)]
            u.log('VRLBangs sample '+str(info)+str([sum(1 for x,y in pts if j<=y<j+10) for j in range(50,130,10)]))
            samples.append(info)
        if i<len(cases):
            pitch,yaw=cases[i]
            sun.set_actor_rotation(u.Rotator(0,pitch,yaw),False)
            direction=sun.get_actor_forward_vector()*-1
            u.log('VRLBangs direction '+str(direction))
            if i==5: frame.set_editor_property('follow_light',None)
            if i>=5: dyn.set_vector_parameter_value('LightWS',u.LinearColor(direction.x,direction.y,direction.z,1))
        else:
            front,a,b,h,back=samples[:5]
            assert min(a[0],b[0],h[0],front[0])>5 and back[0]<5
            assert abs(a[1]-b[1])>1 and h[2]>front[2]
            for tracked,manual in zip(samples[:5],samples[5:]):
                assert abs(tracked[0]-manual[0])<6
                if tracked[0]>5: assert abs(tracked[1]-manual[1])<1 and abs(tracked[2]-manual[2])<1
            u.log('VRLBangs PASS')
    finally:
        if i>=len(cases):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
