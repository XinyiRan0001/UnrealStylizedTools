import unreal as u
for name in ['M_VRLBodySkin','M_VRLToon','M_VRLToon_Auto']:
 mat=u.load_asset('/VRLStylized/Core/'+name)
 lib=u.MaterialEditingLibrary
 assert {'SkinMask','ThinMap'} <= set(map(str,lib.get_texture_parameter_names(mat)))
 for key,val in dict(BodyShading=0,BodySoftness=.09,Threshold=.25,Softness=.05,SkinAmount=0,Scatter=.18,SkinWidth=.45,Transmission=.4).items():
  assert abs(lib.get_material_default_scalar_parameter_value(mat,key)-val)<.00001,(name,key)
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
black=r.create_render_target2d(w,8,8,u.TextureRenderTargetFormat.RTF_RGBA16F)
r.clear_render_target2d(w,black,u.LinearColor(0,0,0,1))
apply(FaceWeight=0,FaceClean=1,FringeEnabled=0,SocketAW=0,SocketBW=0,NormalSmooth=0,
      AmbientStrength=0,SpecularStrength=0,RimStrength=0,Threshold=.92,Softness=.005,
      BodySoftness=.2,SunX=0,SunY=0,SunZ=0,Style=0,CelStrength=1,
      SkinAmount=0,Scatter=.5,SkinWidth=1,Transmission=0,Warmth=(1,0,0),SkinMask=white,ThinMap=white)
cases=[dict(BodyShading=2),dict(BodyShading=0),dict(BodyShading=1),dict(BodySoftness=.001),
       dict(BodySoftness=.2,BodyShading=0,SocketAW=.05,SocketBW=.05),dict(FaceClean=0),
       dict(BodyShading=1,FaceClean=1,SkinAmount=1),dict(ThinMap=black),dict(SkinMask=black),
       dict(SkinMask=white,LightWS=(-1,0,0),Threshold=0,Transmission=2,Scatter=0),
       dict(ThinMap=white),dict(SkinMask=black),dict(SkinMask=white,SkinAmount=0)]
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
   pixel=r.read_render_target_raw_pixel(w,rt,181 if i>=10 else 128,128,False)
   samples.append(tuple(round(v,4) for v in (pixel.r,pixel.g,pixel.b)))
  if i==len(cases):
   done=True
   u.log('VRLBlend samples '+str(samples))
   red=[v[0] for v in samples]
   assert abs(red[0]-red[1])<.01 and red[0]>red[2]+.08
   assert abs(red[0]-red[3])<.01 and abs(red[2]-red[4])<.01 and abs(red[0]-red[5])<.01
   assert red[6]>red[2]+.3 and abs(red[6]-red[7])<.01 and abs(red[8]-red[2])<.01
   assert red[10]>red[9]+.01 and abs(red[9]-red[11])<.01 and abs(red[9]-red[12])<.01
   u.log('VRLBlend Body GPU PASS')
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
