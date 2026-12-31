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
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
mpc=u.load_asset('/VRLStylized/Core/MPC_VRLDebug')
def view():return u.MaterialLibrary.get_vector_parameter_value(w,mpc,'VRLDebugSettings').r
def set_view(mode,tiles=16):
 u.MaterialLibrary.set_vector_parameter_value(w,mpc,'VRLDebugSettings',u.LinearColor(mode,tiles,0,0))
edge=sub.spawn_actor_from_class(u.VRLInnerOutline,u.Vector(),transient=True)
edge.set_editor_property('inner_outline',True)
post=edge.get_component_by_class(u.PostProcessComponent)
assert post.get_editor_property('enabled') and view()==0
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert view()==11 and not post.get_editor_property('enabled'),view()
from pathlib import Path
dest=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
actors=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]
head=next((a for a in actors if a.get_actor_label().startswith('head_')),None)
if head:
 face=head.get_component_by_class(u.SkeletalMeshComponent)
 eyes=(face.get_socket_location('Eye_L')+face.get_socket_location('Eye_R'))*.5
 u.get_editor_subsystem(u.UnrealEditorSubsystem).set_level_viewport_camera_info(eyes+u.Vector(52,0,-14),u.Rotator(0,0,180))
 sub.set_selected_level_actors([])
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

cases=[(i,16) for i in range(12)]+[(7,3),(0,16),(8,16)]
frames=0
samples=[]
masters=[skin,u.load_asset('/VRLStylized/Core/M_VRLBodySkin'),u.load_asset('/VRLStylized/Core/M_VRLToon')]
def tick(dt):
 global frames,dyn
 frames+=1
 if frames==55 and head:
  u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/'DebugOverlap.png'),delay=0.0)
 if frames==85:tabs.close_tab_by_id('VRLStylizedTools')
 if frames==105:
  if view()!=0 or not post.get_editor_property('enabled'):
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
   raise AssertionError(view())
  u.log('VRLDebug panel reset PASS')
  sub.destroy_actor(edge)
 if frames<120:
  if frames%10==0:capture.capture_scene()
  return
 if (frames-120)%8:return
 i=(frames-120)//8
 done=False
 try:
  if i:
   capture.capture_scene()
   points=[r.read_render_target_raw_pixel(w,rt,x,y,False) for x in (97,128,160) for y in (96,128,160)]
   samples.append([(p.r,p.g,p.b) for p in points])
   if i%len(cases)==0:
    def diff(a,b):return max(abs(x-y) for p,q in zip(samples[a],samples[b]) for x,y in zip(p,q))
    u.log('VRLDebug '+masters[i//len(cases)-1].get_name()+' '+str([[round(v,3) for v in case[4]] for case in samples]))
    assert diff(0,13)<.005
    assert diff(7,12)>.01
    assert max(max(abs(x) for px in samples[j] for x in px) for j in (4,5,6,8,9,11))<.001
    assert min(diff(2,8),diff(10,8),diff(14,8))>.01
    samples.clear()
  if i==len(cases)*len(masters):
   u.log('VRLDebug GPU PASS')
   done=True
   return
  if i%len(cases)==0:
   dyn=u.MaterialLibrary.create_dynamic_material_instance(w,masters[i//len(cases)])
   mesh.set_material(0,dyn)
   for key in ('ClothEnabled','HairEnabled','SpecularStrength','StylizedSpecular','MatCapEnabled','GlowEnabled','FaceWeight','SocketFill'):
    dyn.set_scalar_parameter_value(key,0.)
   dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.2,.4,1))
   for key in ('RimStrength','ArtPreview','PaintEnabled'):dyn.set_scalar_parameter_value(key,0.)
  j=i%len(cases)
  if j==14:
   dyn.set_scalar_parameter_value('GlowEnabled',1.)
   dyn.set_scalar_parameter_value('GlowPower',1.)
   dyn.set_vector_parameter_value('GlowColor',u.LinearColor(.25,.5,1,1))
   dyn.set_texture_parameter_value('GlowMap',u.load_asset('/VRLStylized/Core/T_HairWhite'))
  set_view(*cases[j])
  if head and i in (1,2,3,4,7,9):
   u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Debug'+str(i)+'.png')),delay=0.0)
 except Exception:
  done=True
  raise
 finally:
  if done:
   u.unregister_slate_post_tick_callback(handle)
   set_view(0)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
