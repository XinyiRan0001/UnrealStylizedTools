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
frame=next(c for c in head.get_components_by_class(u.ActorComponent) if 'VRLFaceFrame' in c.get_class().get_name())
assert frame.get_editor_property('dynamic_hair')
sun=sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(),transient=True)
sun.get_component_by_class(u.DirectionalLightComponent).set_intensity(0)
sun.set_actor_rotation(u.Rotator(0,-30,180),False)
frame.set_editor_property('follow_light',sun)
origin=hair.get_actor_location()
frames=0
samples=[]
sk=hair.get_component_by_class(u.SkeletalMeshComponent)
assets=[u.load_asset('/Game/Character/final-repaired/SkeletalMeshes/'+name) for name in ('walkingIdle','Idle')]
skeleton=sk.get_skeletal_mesh_asset().get_editor_property('skeleton')
u.log('VRLBangs hair skeleton '+str(skeleton))
for a in assets:
    u.log('VRLBangs clip '+str(a)+' '+str(a.get_editor_property('skeleton') if isinstance(a,u.AnimSequence) else None))
clip=next((a for a in assets if isinstance(a,u.AnimSequence) and a.get_editor_property('skeleton')==skeleton),None)
anchor=sk.get_socket_location('Head')
u.log('VRLBangs initial '+str(anchor)+' '+str(u.SystemLibrary.get_component_bounds(sk)))
if clip:
    sk.override_animation_data(clip,True,False,0.,1.)
    sk.set_update_animation_in_editor(True)
cases=[0,.1,.25,.4,.55,.8,0]
def tick(dt):
    global frames
    frames+=1
    if frames==12:
        delta=anchor-sk.get_socket_location('Head')
        u.log('VRLBangs adjust '+str(delta))
        hair.set_actor_location(origin+delta,False,True)
    if frames<18 or (frames-18)%8:return
    i=(frames-18)//8
    try:
        if i:
            u.log('VRLBangs head '+str(sk.get_socket_location('Head'))+' '+str(u.SystemLibrary.get_component_bounds(sk)))
            capture.capture_scene()
            pts=set()
            for x in range(103,154):
                for y in range(65,100):
                    p=r.read_render_target_raw_pixel(w,rt,x,y)
                    if p.r>.3 and abs(p.r-p.g)<.002 and abs(p.r-p.b)<.002: pts.add((x,y))
            samples.append(pts)
            u.log('VRLBangs live '+str((cases[i-1],len(pts),sum(x for x,y in pts)/max(1,len(pts)),len(pts^samples[0]))))
        if i<len(cases):
            if clip:
                sk.set_animation_mode(u.AnimationMode.ANIMATION_BLUEPRINT)
                sk.override_animation_data(clip,True,False,cases[i]*clip.get_play_length(),1.)
                u.log('VRLBangs position '+str(sk.get_position()))
            else:
                bone=sk.get_bone_name(0)
                if i==1:sk.hide_bone_by_name(bone,u.PhysBodyOp.PBO_NONE)
                if i==5:sk.un_hide_bone_by_name(bone)
            mesh.set_custom_primitive_data_float(31,9312)
        else:
            assert max(len(a^samples[0]) for a in samples)>5
            assert len(samples[-1]^samples[0])==0
            u.log('VRLBangs deformation PASS '+str(clip))
    finally:
        if i>=len(cases):
            hair.set_actor_location(origin,False,True)
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
