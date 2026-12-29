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
def capture_mask(label):
    capture.capture_scene()
    pts=[(x,y) for x in range(90,167,2) for y in range(90,124,2) if r.read_render_target_raw_pixel(w,rt,x,y).r>.8]
    both=[]
    for side in (0,1):
        part=[(x,y) for x,y in pts if (x>=128)==side and 61<y<184]
        both.append(part)
    def info(p):
        if not p:return []
        x,y=zip(*p)
        return [len(p),min(x),max(x),min(y),max(y),round(sum(x)/len(x),2),round(sum(y)/len(y),2)]
    u.log('VRLEye '+label+' '+str([info(p) for p in both]))
    return both
def center(p,k):return sum(i[k] for i in p)/len(p)
def light(side):
    dyn.set_vector_parameter_value('LightWS',u.LinearColor(0,side,0,1))
def view(i):mesh.set_custom_primitive_data_float(31,9300+i)
frames=0
results=[]
cases=[(0,0,0,0),(40,0,0,0),(-40,0,0,0),(40,1,0,0),(0,0,1,0),(0,0,0,1),(90,0,0,0),(-90,0,0,0)]
def tick(dt):
    global frames
    frames+=1
    if frames<20 or (frames-20)%5:return
    index=(frames-20)//5
    try:
        if index:
            xy=capture_mask(str(index))
            results.append([(center(p,0),center(p,1),len(p)) for p in xy])
        if index<len(cases):
            angle,mirror,rot,height=cases[index]
            view(10)
            dyn.set_scalar_parameter_value('SocketLineSoftness',0)
            for key,v in dict(SocketAngle=angle,SocketMirror=mirror,SocketRotationFollow=rot,SocketHeightFollow=height).items():
                dyn.set_scalar_parameter_value(key,v)
            dyn.set_vector_parameter_value('LightWS',u.LinearColor(0,1,1,1))
        else:
            base,pos,neg,mir,rot,height,p90,n90=results
            diff=lambda a,b:[a[i][0]-b[i][0] for i in range(2)]
            x,y=diff(pos,neg)
            assert x*y>1
            x,y=diff(mir,base)
            assert x*y<-.5
            assert all(abs(v)>1 for v in diff(rot,base))
            assert all(height[i][2]>base[i][2] for i in range(2))
            assert all(abs(v)>3 for v in diff(p90,n90))
            u.log('VRLEye Angle PASS')
    finally:
        if index>=len(cases):
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)

