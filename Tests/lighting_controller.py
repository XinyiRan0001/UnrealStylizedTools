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
editor.set_level_viewport_camera_info(center+u.Vector(52,0,-14),u.Rotator(0,0,180))
sub.set_selected_level_actors([])

u.SystemLibrary.execute_console_command(w,'r.EyeAdaptationQuality 0')
suns=[a for a in sub.get_all_level_actors() if isinstance(a,u.DirectionalLight)]
def light(a):return a.get_component_by_class(u.DirectionalLightComponent)
if not suns:suns.append(sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(),transient=True))
sun=max(suns,key=lambda a:light(a).get_editor_property('intensity'))
key=light(sun)
mpc=u.load_asset('/VRLStylized/Core/MPC_VRLLighting')
def value(n):return u.MaterialLibrary.get_vector_parameter_value(w,mpc,n)
def state():
 c=key.get_editor_property('light_color')
 r=sun.get_actor_rotation()
 return ((c.r,c.g,c.b,c.a),key.get_editor_property('intensity'),key.get_editor_property('shadow_amount'),tuple(round(x,4) for x in (r.pitch,r.yaw,r.roll)))
original=state()
rig=u.VRLLightingController.add_to_key(sun)
assert rig and original==state()
u.log('VRLLight key '+str(original)+' '+str(value('RigDirection')))
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
looks=['Studio','Daylight','Sunset','Night']
views=['Warm','Warm2','Warm3','Warm4','Warm5']+looks+['Left','Right','Off','Fill','Rim','Restore']
frames=0
def tick(dt):
 global frames
 frames+=1
 i=frames//55
 try:
  if i>=len(views):
   assert all((dest/('Light'+v+'.png')).exists() for v in views)
   u.log('VRLLight PASS')
   return
  name=views[i]
  if frames%55==5:
   if name.startswith('Warm'):rig.apply_lighting_preset(0)
   if name in looks:rig.apply_lighting_preset(looks.index(name))
   if name=='Left':
    rig.apply_lighting_preset(0)
    rig.set_editor_property('key_yaw',-60.)
   if name=='Right':sun.set_actor_rotation(u.Rotator(0,-32,-120),False)
   if name=='Off':rig.set_editor_property('accents',False)
   if name=='Fill':
    rig.set_editor_property('accents',True)
    rig.set_editor_property('rim_enabled',False)
    rig.set_editor_property('fill_intensity',1.5)
   if name=='Rim':
    rig.set_editor_property('fill_enabled',False)
    rig.set_editor_property('rim_enabled',True)
    rig.set_editor_property('rim_intensity',2.5)
   if name=='Restore':
    rig.apply_lighting_preset(0)
    rig.restore_original_key()
  if frames%55==30:
   direct=value('RigDirection')
   u.log('VRLLight '+name+' '+str(direct)+' '+str(value('RigKey'))+' '+str(value('RigFill')))
   assert direct.a>.99 and abs(direct.g+sun.get_actor_forward_vector().y)<.001
   if name in looks:assert abs(value('RigKey').a-[1.,1.25,1.4,.65][looks.index(name)])<.001
   if name=='Off':assert value('RigFill').a==0 and value('RigRim').a==0
   if name=='Fill':assert value('RigFill').a==1.5 and value('RigRim').a==0
   if name=='Rim':assert value('RigFill').a==0 and value('RigRim').a==2.5
   if name=='Restore':assert state()==original,(state(),original)
   u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Light'+name+'.png')),delay=0.0)
 except Exception:
  i=len(views)
  raise
 finally:
  if i>=len(views):
   u.unregister_slate_post_tick_callback(handle)
   tabs.close_tab_by_id('VRLStylizedTools')
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
