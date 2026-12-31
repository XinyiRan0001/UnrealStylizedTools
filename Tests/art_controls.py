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
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(0,dyn)
dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.2,.4,1))
dyn.set_vector_parameter_value('ClothTint',u.LinearColor(1,1,1,1))

white=u.load_asset('/VRLStylized/Core/T_HairWhite')
gray=u.load_asset('/VRLStylized/Core/T_HairNeutral')
cases=[
 dict(PaintEnabled=1,PaintMode=0,PaintInvert=0,PaintStrength=1,PaintMap=white,ArtPreview=1,EditNormals=0,EditMask=white),
 dict(PaintInvert=1),dict(PaintMode=1),dict(PaintMode=2,PaintMap=gray),dict(PaintInvert=0,PaintMap=white,PaintStrength=.5),
 dict(ArtPreview=3,EditMask=gray),dict(ArtPreview=2,PaintEnabled=0,EditMask=white),
 dict(EditNormals=1,EditWeight=1,EditShape=0,EditAxis=(0,0,1)),
 dict(EditShape=1,EditCenter=(0,0,0),EditRadii=(50,50,16)),
 dict(EditShape=2),dict(EditWeight=0),
 dict(EditWeight=1,EditShape=0,EditMask=gray),dict(EditWeight=128/255,EditMask=white),
 dict(ArtPreview=0,EditNormals=0,PaintEnabled=1,PaintStrength=1,PaintMode=0,PaintInvert=1),
 dict(PaintMode=1),dict(PaintMode=2,PaintMap=gray),dict(PaintEnabled=0)]
frames=0
samples=[]
masters=[skin,u.load_asset('/VRLStylized/Core/M_VRLBodySkin'),u.load_asset('/VRLStylized/Core/M_VRLToon')]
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
   points=[r.read_render_target_raw_pixel(w,rt,x,y,False) for x in (97,128,160) for y in (96,128,160)]
   samples.append([(p.r,p.g,p.b) for p in points])
   if i%len(cases)==0:
    def diff(a,b):return max(abs(x-y) for p,q in zip(samples[a],samples[b]) for x,y in zip(p,q))
    vals=[round(v[4][0],4) for v in samples]
    u.log('VRLArt '+masters[i//len(cases)-1].get_name()+' '+str(vals)+' deltas '+str([diff(a,b) for a,b in [(6,7),(7,8),(8,9),(6,10),(11,12),(13,14),(15,16)]]))
    unit=vals[2]
    assert unit>.01
    for j,ratio in enumerate([.5,0,1,.5,.75,128/255]):assert abs(vals[j]/unit-ratio)<.01,(j,vals)
    assert min(diff(6,7),diff(7,8),diff(8,9),diff(13,14))>.02
    assert max(diff(6,10),diff(11,12),diff(15,16))<.005
    samples.clear()
  if i==len(cases)*len(masters):
   u.log('VRLArt GPU PASS')
   done=True
   return
  if i%len(cases)==0:
   dyn=u.MaterialLibrary.create_dynamic_material_instance(w,masters[i//len(cases)])
   mesh.set_material(0,dyn)
   for key in ('ClothEnabled','HairEnabled','SpecularStrength','StylizedSpecular','MatCapEnabled','GlowEnabled','FaceWeight','SocketFill'):
    dyn.set_scalar_parameter_value(key,0.)
   dyn.set_vector_parameter_value('LightWS',u.LinearColor(1,.2,.4,1))
  for key,val in cases[i%len(cases)].items():
   if isinstance(val,tuple):dyn.set_vector_parameter_value(key,u.LinearColor(*val,1))
   elif isinstance(val,u.Texture):dyn.set_texture_parameter_value(key,val)
   else:dyn.set_scalar_parameter_value(key,val)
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
