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
masters=[u.load_asset('/VRLStylized/Core/'+n) for n in ('M_VRLToon','M_VRLToon_Auto','M_VRLBodySkin')]
mpc=u.load_asset('/VRLStylized/Core/MPC_VRLDebug')
def debug(n):u.MaterialLibrary.set_vector_parameter_value(w,mpc,'VRLDebugSettings',u.LinearColor(n,16,0,0))
white=(1,1,1)
cases=[
 dict(BaseTint=(.25,.5,.75)), dict(ColorSaturation=0),
 dict(ColorSaturation=1,TextureSimplify=1,ColorSteps=2),
 dict(TextureSimplify=0,BaseTint=white,LightGrade=(.4,.6,.8)),
 dict(MaterialStyle=1,LightGrade=white,WarmColor=(.95,.55,.1),CoolColor=(.2,.4,.8)),
 dict(LightWS=(0,1,0)),dict(RampAssigned=1,RampMap=plain,RampStrength=1),
 dict(MaterialStyle=0),dict(RampStrength=0,DarkGrade=(.5,.25,.125)),
 dict(LightWS=(1,0,0),DarkGrade=white,RimStrength=1,RimPower=1,RimColor=(1,.5,.25)),
 dict(RimPower=8),dict(RimStrength=0),dict(MaterialStyle=1,RimStrength=1,ColorSaturation=0,BaseTint=(.25,.5,.75))]
frames=0
samples=[]
def tick(dt):
 global frames,dyn
 frames+=1
 if frames<90:
  if frames%10==0:capture.capture_scene()
  return
 if (frames-90)%6:return
 i=(frames-90)//6
 done=False
 try:
  if i:
   capture.capture_scene()
   def rgb(x):
    px=r.read_render_target_raw_pixel(w,rt,x,128,False)
    return (px.r,px.g,px.b)
   samples.append((rgb(128),[rgb(x) for x in range(173,189)]))
   if i%len(cases)==0:
    name=masters[i//len(cases)-1].get_name()
    vals=[tuple(round(x,4) for x in sample[0]) for sample in samples]
    rims=[max(col[0] for col in samples[j][1]) for j in (9,10,11)]
    u.log('VRLBase '+name+' '+str(vals)+' rims '+str(rims))
    luma=.25*.2126+.5*.7152+.75*.0722
    expected=[(.25,.5,.75),(luma,)*3,white,(.4,.6,.8),(.95,.55,.1),(.1,.2,.4),(.1,.2,.4),white,(.5,.25,.125),(0,0,0),(0,0,0),(0,0,0),(.25,.5,.75)]
    for j,target in enumerate(expected):
     assert max(abs(a-b) for a,b in zip(vals[j],target))<.025,(j,target,vals[j])
    assert rims[0]>.1 and rims[1]<rims[0] and rims[2]<.001,rims
    samples.clear()
  if i==len(cases)*len(masters):
   done=True
   u.log('VRLBase GPU PASS')
   return
  j=i%len(cases)
  if not j:
   mat=masters[i//len(cases)]
   dyn=u.MaterialLibrary.create_dynamic_material_instance(w,mat)
   mesh.set_material(0,dyn)
   apply(Albedo=plain,LightWS=(1,0,0),Threshold=.25,Softness=.02,FaceWeight=0,SkinMode=0,SkinAmount=1,
         KeyStrength=1,Fill=0,Scatter=0,Transmission=0,NormalSmooth=0,AmbientStrength=0,SpecularStrength=0,
         CelStrength=1,LineWidth=0,ShadowTint=white,RampStrength=0,HairEnabled=0,MatCapEnabled=0,StylizedSpecular=0)
  debug(6 if j in (9,10,11) else 1 if j==12 else 0)
  apply(**cases[j])
 except Exception:
  done=True
  raise
 finally:
  if done:
   debug(0)
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
