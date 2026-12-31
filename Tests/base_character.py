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
editor.set_level_viewport_camera_info(center+u.Vector(42,0,-8),u.Rotator(0,0,180))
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
materials=[]
for actor in actors:
 part=comp(actor)
 for idx,source in enumerate(part.get_materials()):
  if source and source.get_base_material().get_name() in ('M_VRLBodySkin','M_VRLToon','M_VRLToon_Auto'):
   dyn=u.MaterialLibrary.create_dynamic_material_instance(w,source)
   part.set_material(idx,dyn)
   materials.append((part,idx,source,dyn))
assert materials
frames=0
modes=['Toon','CoolWarm','Rim','RimDebug']
debug=u.load_asset('/VRLStylized/Core/MPC_VRLDebug')
def view(mode):u.MaterialLibrary.set_vector_parameter_value(w,debug,'VRLDebugSettings',u.LinearColor(mode,16,0,0))
def tick(dt):
 global frames
 frames+=1
 done=False
 try:
  i=frames//60
  if i==len(modes):
   done=True
   shots=[(dest/('Base'+name+'.png')).read_bytes() for name in modes]
   assert len(set(shots))==4
   u.log('VRLBase character PASS '+str(len(materials)))
   return
  if frames%60==1:
   for part,idx,source,dyn in materials:
    dyn.set_scalar_parameter_value('MaterialStyle',1. if i>0 else 0.)
    dyn.set_scalar_parameter_value('RimStrength',.85 if i>1 else 0.)
    dyn.set_scalar_parameter_value('RimPower',1.5)
   view(6 if i==3 else 0)
  if frames%60==35:
   u.AutomationLibrary.take_high_res_screenshot(512,512,str(dest/('Base'+modes[i]+'.png')),delay=0.0)
 except Exception:
  done=True
  raise
 finally:
  if done:
   view(0)
   for part,idx,source,dyn in materials:part.set_material(idx,source)
   sun.set_actor_rotation(original,False)
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
