import unreal as u
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
actors=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]
def comp(a):return a.get_component_by_class(u.SkeletalMeshComponent)
head=next(a for a in actors if a.get_actor_label().startswith('head_'))
mesh=comp(head)
hair=[a for a in actors if 'hair' in a.get_actor_label().lower()]
front=next(a for a in hair if a.get_actor_label()=='frontHair')
m=u.MaterialEditingLibrary
r=u.RenderingLibrary
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
center=(mesh.get_socket_location('Eye_L')+mesh.get_socket_location('Eye_R'))*.5
from pathlib import Path
dest=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
editor.set_level_viewport_camera_info(center+u.Vector(28,0,-3),u.Rotator(0,0,180))
sub.set_selected_level_actors([])

u.SystemLibrary.execute_console_command(w,'r.EyeAdaptationQuality 0')
suns=[a for a in sub.get_all_level_actors() if isinstance(a,u.DirectionalLight)]
def light(a):return a.get_component_by_class(u.DirectionalLightComponent)
if not suns:suns.append(sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(),transient=True))
sun=max(suns,key=lambda a:light(a).get_editor_property('intensity'))
key=light(sun)
mpc=u.load_asset('/VRLStylized/Core/MPC_VRLLighting')
original=sun.get_actor_rotation()
rig=u.VRLLightingController.add_to_key(sun)
sun.set_actor_rotation(u.Rotator(-30,0,109),False)
slot=next(i for i,m in enumerate(mesh.get_materials()) if m and m.get_base_material().get_name()=='M_VRLBodySkin')
skin=mesh.get_material(slot)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,skin)
mesh.set_material(slot,dyn)
for k,v in dict(FringeEnabled=1,FringeStrength=.9,FringeProtection=.75,FringeDrop=.08,FaceWeight=1,FaceOffset=-.36).items():
 dyn.set_scalar_parameter_value(k,v)
dyn.set_vector_parameter_value('FringeTint',u.LinearColor(.43,.21,.42,1))
frames=0
modes=['Multiply','Min','Unified','Artistic']
def tick(dt):
 global frames
 frames+=1
 done=False
 try:
  i=frames//60
  if i==len(modes):
   done=True
   assert all((dest/('Blend'+name+'.png')).exists() for name in modes)
   u.log('VRLBlend character PASS')
   return
  if frames%60==1:dyn.set_scalar_parameter_value('FringeBlend',float(i))
  if frames%60==35:
   u.AutomationLibrary.take_high_res_screenshot(512,512,str(dest/('Blend'+modes[i]+'.png')),delay=0.0)
 except Exception:
  done=True
  raise
 finally:
  if done:
   mesh.set_material(slot,skin)
   sun.set_actor_rotation(original,False)
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
