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

dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
mesh.set_custom_primitive_data_float(17,50.)
mesh.set_custom_primitive_data_float(20,1.)
white=u.load_asset('/VRLStylized/Core/T_HairWhite')
plain=u.load_asset('/Engine/EngineResources/WhiteSquareTexture')
def apply(**settings):
 for k,val in settings.items():
  if isinstance(val,tuple):dyn.set_vector_parameter_value(k,u.LinearColor(*val,1))
  elif isinstance(val,u.Texture):dyn.set_texture_parameter_value(k,val)
  else:dyn.set_scalar_parameter_value(k,float(val))
apply(Albedo=plain,BaseTint=(1,1,1),FaceWeight=1,FaceWidth=3,FaceHeight=3,FaceShiftX=0,FaceShiftY=0,FaceDepth=0,
      LightWS=(1,0,0),FringeMap=white,FringeEnabled=1,FringeDistance=0,FringeDrop=0,FringeStrength=1,
      SkinMode=0,FaceOffset=-3,ShadowTint=(.25,.5,.75),FringeTint=(.5,.25,.5),KeyStrength=1,Fill=0,Scatter=0,
      Transmission=0,LineWidth=0,RampStrength=0,MatCapEnabled=0,HairEnabled=0,StylizedSpecular=0,ClothEnabled=0,
      SocketFill=0,GlowEnabled=0,ArtPreview=0,PaintEnabled=0)
cases=[dict(FringeEnabled=0),dict(FringeEnabled=1,FringeBlend=0),dict(FringeBlend=1),dict(FringeBlend=2),
       dict(FringeBlend=3,FringeProtection=0),dict(FringeProtection=1),dict(FringeProtection=.75),
       dict(FaceOffset=3,FringeBlend=2),dict(FringeTint=(.01,.1,.95)),dict(FringeEnabled=0),
       dict(RampStrength=1,RampAssigned=1,RampMap=plain,FringeEnabled=1),dict(FringeStrength=0)]
cases.extend([
 dict(FringeEnabled=0,FaceOffset=-3,FaceMatchShadow=0,FaceTint=(.12,.42,.67),FaceClean=1),
 dict(MatCapEnabled=1,MatCapTint=(1,1,1),MatCapMap=white,MatCapMask=white,MatCapIntensity=1,MatCapBlend=0),
 dict(FaceClean=0),
 dict(FaceClean=1,MatCapEnabled=0,FaceMatchShadow=1,RampAssigned=0,FaceRampPoint=.1),
 dict(FaceRampPoint=.5),
 dict(FaceEnabled=0,FaceRampPoint=.1),
 dict(FaceMatchShadow=0,FaceRampPoint=.5,FaceTint=(1,0,0)), dict(FaceEnabled=1,FaceShiftX=30,FaceMatchShadow=0),dict(FaceMatchShadow=1,FaceRampPoint=.1)])
frames=0
samples=[]
def tick(dt):
 global frames
 frames+=1
 if frames<90:
  if frames%10==0:capture.capture_scene()
  return
 if (frames-90)%8:return
 i=(frames-90)//8
 done=False
 try:
  if i:
   capture.capture_scene()
   pixel=r.read_render_target_raw_pixel(w,rt,128,128,False)
   samples.append(tuple(round(v,4) for v in (pixel.r,pixel.g,pixel.b)))
  if i==len(cases):
   done=True
   u.log('VRLBlend samples '+str(samples))
   unit=samples[9][0]
   assert unit>.01
   expected=[(.25,.5,.75),(.125,.125,.375),(.25,.25,.5),(.25,.5,.75),
             (.125,.125,.375),(.25,.25,.5),(.21875,.21875,.46875),(.25,.5,.75),(.25,.5,.75),
             (1,1,1),(1,1,1),(1,1,1)]
   for j,ref in enumerate(expected):
    assert max(abs(v/unit-goal) for v,goal in zip(samples[j],ref))<.01,(j,ref,samples[j])
   u.log('VRLBlend GPU PASS')
   for j in (12,13):
    assert max(abs(v/unit-goal) for v,goal in zip(samples[j],(.12,.42,.67)))<.015,(j,samples[j])
   assert samples[14][0]>samples[13][0]+.3*unit
   assert abs(samples[15][0]-samples[16][0])>.025*unit
   assert samples[17]==samples[18]==samples[19]==samples[20]
   u.log('VRLFaceControls GPU PASS')
  else:apply(**cases[i])
 except Exception:
  done=True
  raise
 finally:
  if done:
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
