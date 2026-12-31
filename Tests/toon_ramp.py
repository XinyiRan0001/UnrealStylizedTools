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

# -VRLRampTest invokes the panel's real stop editing and Make Unique operations.
m=u.MaterialEditingLibrary
lut=m.get_material_instance_texture_parameter_value(skin,'RampMap')
assert lut and lut.get_name().startswith('T_ToonRamp'),lut

assert lut.get_editor_property('srgb')
assert m.get_material_instance_scalar_parameter_value(skin,'RampStrength')==1
masters=[u.load_asset('/VRLStylized/Core/'+n) for n in ('M_VRLToon','M_VRLToon_Auto','M_VRLBodySkin')]
frames=0
samples=[]
dyn=None
def tick(dt):
 global frames,dyn
 frames+=1
 if frames<120:
  if frames%10==0:capture.capture_scene()
  return
 if (frames-120)%8:return
 i=(frames-120)//8
 done=False
 try:
  if i:
   capture.capture_scene()
   colors=[r.read_render_target_raw_pixel(w,rt,x,128,False) for x in range(82,175,4)]
   samples.append([p.r for p in colors])
   if i%4==0:
    def diff(a,b):return max(abs(x-y) for x,y in zip(samples[a],samples[b]))
    error=max(abs(.5*(x+y)-z) for x,y,z in zip(samples[0],samples[1],samples[2]))
    u.log('VRLRamp '+masters[i//4-1].get_name()+' differences '+str((diff(0,1),error,diff(1,3))))
    assert diff(0,1)>.02 and error<.006 and diff(1,3)>.02
    samples.clear()
  if i==12:
   dims=(lut.blueprint_get_size_x(),lut.blueprint_get_size_y())
   u.log('VRLRamp final size '+str(dims))
   assert dims==(512,1),dims
   done=True
   u.log('VRLRamp GPU PASS')
   return
  if i%4==0:
   dyn=u.MaterialLibrary.create_dynamic_material_instance(w,masters[i//4])
   mesh.set_material(0,dyn)
   dyn.set_texture_parameter_value('RampMap',lut)
   dyn.set_vector_parameter_value('LightWS',u.LinearColor(0,1,0,1))
   for key,v in dict(RampAssigned=1,FaceWeight=0,SkinAmount=1,LineWidth=0,SpecularStrength=0,Threshold=0,Softness=.45,AmbientStrength=0,RampStart=0,RampPivot=.5).items():
    dyn.set_scalar_parameter_value(key,v)
  dyn.set_scalar_parameter_value('RampStrength',[0.,1.,.5,1.][i%4])
  if i%4==3:
   dyn.set_scalar_parameter_value('LineWidth',10.)
   dyn.set_scalar_parameter_value('LineOpacity',1.)
   dyn.set_vector_parameter_value('LineColor',u.LinearColor(0,1,0,1))
 except Exception:
  done=True
  raise
 finally:
  if done:
   u.unregister_slate_post_tick_callback(handle)
   tabs.close_tab_by_id('VRLStylizedTools')
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
