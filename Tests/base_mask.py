import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
center=u.Vector(0,0,8500)
sphere=sub.spawn_actor_from_class(u.StaticMeshActor,center,transient=True)
mesh=sphere.get_component_by_class(u.StaticMeshComponent)
mesh.set_static_mesh(u.load_asset('/Engine/BasicShapes/Sphere'))
skin=u.load_asset('/VRLStylized/Core/M_VRLBodySkin')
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

plain=u.load_asset('/Engine/EngineResources/WhiteSquareTexture')
def apply(**settings):
 for k,val in settings.items():
  if isinstance(val,tuple):dyn.set_vector_parameter_value(k,u.LinearColor(*val,1))
  elif isinstance(val,u.Texture):dyn.set_texture_parameter_value(k,val)
  else:dyn.set_scalar_parameter_value(k,float(val))
m=u.MaterialEditingLibrary
for mat in ('M_VRLToon','M_VRLToon_Auto','M_VRLBodySkin'):
 base=u.load_asset('/VRLStylized/Core/'+mat)
 mask=m.get_material_property_input_node(base,u.MaterialProperty.MP_OPACITY_MASK)
 assert mask and 'FrontMode' in mask.get_editor_property('code'),mat
 assert 'VRLFrontCull' in map(str,m.get_scalar_parameter_names(base)),mat
u.log('VRLMask graph PASS')
mi=u.MaterialInstanceConstant()
m.set_material_instance_parent(mi,u.load_asset('/VRLStylized/Core/M_VRLToon_Auto'))
P=mi.get_editor_property('base_property_overrides')
for k,val in dict(override_blend_mode=True,blend_mode=u.BlendMode.BLEND_MASKED,override_two_sided=True,two_sided=True,override_opacity_mask_clip_value=True,opacity_mask_clip_value=.5).items():
 P.set_editor_property(k,val)
mi.set_editor_property('base_property_overrides',P)
m.update_material_instance(mi)
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,mi)
mesh.set_material(0,dyn)
apply(Albedo=plain,LightWS=(1,0,0),ShadowTint=(1,1,1),AmbientStrength=0,SpecularStrength=0,CelStrength=1,FaceWeight=0)
cases=[(0,1),(0,.2),(1,.2),(2,.2),(2,1),(0,.2),(0,1),(0,.2)]
# A new masked permutation can still be compiling after FinishAll.
import time
started=time.monotonic()
frames=0
results=[]
def tick(dt):
 global frames
 frames+=1
 if frames<100:
  if frames%10==0:capture.capture_scene()
  return
 if frames==100:
  capture.capture_scene()
  warm=r.read_render_target_raw_pixel(w,rt,128,128,False)
  if warm.r<.1 and time.monotonic()-started<240:
   frames=90
   return
  u.log('VRLMask warmup '+str(warm))
 if (frames-100)%8:return
 i=(frames-100)//8
 done=False
 try:
  if i:
   capture.capture_scene()
   r.read_render_target_raw_pixel(w,rt,128,128,False)
   capture.capture_scene()
   pixel=r.read_render_target_raw_pixel(w,rt,128,128,False)
   results.append((pixel.r,pixel.a))
  if i==len(cases):
   done=True
   u.log('VRLMask results '+str(results))
   assert [v[0]>.1 for v in results]==[True,False,True,False,True,False,True,False]
   u.log('VRLMask GPU PASS')
  else:
   flag,a=cases[i]
   dyn.set_scalar_parameter_value('VRLFrontCull',float(flag))
   dyn.set_vector_parameter_value('BaseTint',u.LinearColor(1,1,1,a))
 except Exception:
  done=True
  raise
 finally:
  if done:
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
