import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
head=next(a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor) and a.get_actor_label().startswith('head_'))
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary
asset=head.get_component_by_class(u.SkeletalMeshComponent).get_editor_property('skeletal_mesh_asset')
actor=sub.spawn_actor_from_object(asset,u.Vector(0,0,9000),transient=True)
mesh=actor.get_component_by_class(u.SkeletalMeshComponent)
center,extent=actor.get_actor_bounds(False)
camera=sub.spawn_actor_from_class(u.SceneCapture2D,center+u.Vector(2*max(extent.z,extent.y),0,0),u.Rotator(0,0,180),transient=True)
capture=camera.get_component_by_class(u.SceneCaptureComponent2D)
rt=r.create_render_target2d(w,256,256)
capture.set_editor_property('texture_target',rt)
capture.set_editor_property('capture_every_frame',False)
capture.set_editor_property('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
capture.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
capture.show_only_actor_components(actor)
mat=u.load_asset('/VRLStylized/Core/M_VRLOutline')
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,mat)
dyn.set_vector_parameter_value('OutlineColor',u.LinearColor(4,0,0,1))
dyn.set_scalar_parameter_value('OutlineWidth',2.5)
dyn.set_scalar_parameter_value('OutlineMaxWidth',5.)
dyn.set_scalar_parameter_value('DeformationInfluence',1.)
for i in range(mesh.get_num_materials()):
 mesh.set_material(i,u.load_asset('/VRLStylized/Core/MI_VRLToon'))
 mesh.set_overlay_material(dyn,True,i)
mesh.set_custom_primitive_data_float(30,8173.)
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
fn=next(getattr(mesh,k) for k in dir(mesh) if k.startswith('set_vertex_color_override'))
frames=0
values=[]
def tick(dt):
 global frames
 frames+=1
 if frames<40:return
 i=(frames-40)//25
 done=False
 try:
  if (frames-40)%25==0:
   a=[0,127,254,127][i]
   fn(0,[u.LinearColor(1,1,1,a/255.)]*65536)
  if (frames-40)%25==19:
   capture.capture_scene()
   colors=r.read_render_target_raw(w,rt)
   values.append(sum(c.r>.08 and c.r>3*c.g and c.r>3*c.b for c in colors))
   u.log('VRLStrain pixels '+str(values))
   if i==3:
    done=True
    assert values[0]<values[1]<values[2] and abs(values[1]-values[3])<50
    u.log('VRLStrain GPU PASS')
 except Exception:
  done=True
  raise
 finally:
  if done:
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
