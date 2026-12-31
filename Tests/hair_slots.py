import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
parts=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]
u.log('VRLBangs actors '+str([a.get_actor_label() for a in parts]))
hair=next(a for a in parts if 'fronthair' in a.get_actor_label().lower() or 'fronthair' in a.get_component_by_class(u.SkeletalMeshComponent).get_skeletal_mesh_asset().get_name().lower())

mesh=head.get_component_by_class(u.SkeletalMeshComponent)
skin=u.load_asset('/Game/VRL/Instances/MI_Skin_MI_Toon_Body')
mesh.set_material(0,skin)
# Temporary fixture in an unattended NewMap process, never save the test level or source mesh.
assert '-VRLSlotTest' in u.SystemLibrary.get_command_line() and '-unattended' in u.SystemLibrary.get_command_line()
src=hair.get_component_by_class(u.SkeletalMeshComponent)
asset=src.get_skeletal_mesh_asset()
mats=list(asset.get_editor_property('materials'))
assert len(mats)==1,len(mats)
asset.set_editor_property('materials',mats+[mats[0]])
selected=u.load_asset('/VRLStylized/Core/M_VRLHairCaster')
other=u.load_asset('/Engine/EngineMaterials/DefaultMaterial')
assert selected and other
src.set_material(0,selected)
src.set_material(1,other)
def clone(label,reverse):
 a=sub.spawn_actor_from_class(u.SkeletalMeshActor,hair.get_actor_location(),transient=True)
 a.set_actor_label(label)
 part=a.get_component_by_class(u.SkeletalMeshComponent)
 part.set_skeletal_mesh_asset(asset)
 a.set_actor_transform(hair.get_actor_transform(),False,True)
 part.set_material(0,other if reverse else selected)
 part.set_material(1,selected if reverse else other)
 rule=u.AttachmentRule.KEEP_WORLD
 a.attach_to_actor(hair.get_attach_parent_actor(),'None',rule,rule,rule,False)
 return a
extra=clone('SecondFringe',False)
excluded=clone('ExcludedGeometry',True)
origin=hair.get_actor_location()
extra.set_actor_location(origin+u.Vector(0,8,0),False,True)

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
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
live_rt=dyn.get_texture_parameter_value('FringeLive')
u.log('VRLBangs center '+str(center)+' live '+str(live_rt)+' flip '+str(frame.get_editor_property('flip_forward')))
for key,val in dict(FringeDistance=0,FringeDrop=.04,FaceWidth=3,FaceHeight=3,FaceShiftX=0,FaceShiftY=0,FaceDepth=-.25,FringeSoftness=0,SunX=1,SunY=0,SunZ=0).items():
 dyn.set_scalar_parameter_value(key,val)
frames=0
samples=[]
areas=[]
cases=[(True,0,8),(True,0,80),(True,80,8),(True,80,80),(False,80,80),(True,0,8)]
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
            raw={(x,y) for x in range(8,512,24) for y in range(8,512,24) if r.read_render_target_raw_pixel(w,live_rt,x,y,False).a<.5}
            u.log('VRLBangs RT area '+str(len(raw))+' face '+str([r.read_render_target_raw_pixel(w,rt,128,y,False) for y in (80,120,160)]))
            areas.append(raw)
            samples.append(pts)
            u.log('VRLBangs live '+str((cases[i-1],len(pts),sum(x for x,y in pts)/max(1,len(pts)),len(pts^samples[0]))))
        if i<len(cases):
            live,offset,second=cases[i]
            extra.set_actor_location(origin+u.Vector(0,second,0),False,True)
            if frame.get_editor_property('dynamic_hair')!=live:frame.set_editor_property('dynamic_hair',live)
            hair.set_actor_location(origin+u.Vector(0,offset,0),False,True)
            mesh.set_custom_primitive_data_float(31,9312)
        else:
            x,y,z,none,_,back=areas
            assert y and z and not none and (y|z)==x==back and len(x)>max(len(y),len(z))
            u.log('VRLBangs slot RT PASS')
            both,left,right,empty,baked,again=samples
            assert min(len(left),len(right),len(baked))>5
            assert len(left^right)>10 and len((left|right)^both)<8
            assert len(empty)<3 and len(both^again)<6
            assert len(baked)>len(left)
            assert src.get_material(0)==selected and src.get_material(1)==other
            u.log('VRLBangs Multiple slots PASS')
    finally:
        if i>=len(cases):
            hair.set_actor_location(origin,False,True)
            u.unregister_slate_post_tick_callback(handle)
            tabs.close_tab_by_id('VRLStylizedTools')
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
