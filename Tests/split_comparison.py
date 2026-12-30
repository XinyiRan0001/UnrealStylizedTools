import unreal as u
from pathlib import Path
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
actors=[a for a in sub.get_all_level_actors() if isinstance(a,u.SkeletalMeshActor)]
head=next(a for a in actors if a.get_actor_label().startswith('head_'))
root=head.get_attach_parent_actor() or head
def comp(a):return a.get_component_by_class(u.SkeletalMeshComponent)
def snapshot():return [[m.get_path_name() if m else None for m in comp(a).get_materials()] for a in actors]
saved=snapshot()
suns=[a for a in sub.get_all_level_actors() if isinstance(a,u.DirectionalLight)]
def states():
 return ([comp(a).is_component_tick_enabled() for a in actors],
         [comp(a).is_clothing_simulation_suspended() for a in actors],
         [tuple(round(x,3) for x in (a.get_actor_rotation().pitch,a.get_actor_rotation().yaw,a.get_actor_rotation().roll)) for a in suns])
before=states()
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
w=editor.get_editor_world()
eyes=(comp(head).get_socket_location('Eye_L')+comp(head).get_socket_location('Eye_R'))*.5
editor.set_level_viewport_camera_info(eyes+(u.Vector(30,0,-3) if 'VRLShadowTest' in u.SystemLibrary.get_command_line() else u.Vector(52,0,-14)),u.Rotator(0,0,180))
sub.set_selected_level_actors([root])
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
if tabs.does_tab_exist('VRLStylizedTools'):tabs.close_tab_by_id('VRLStylizedTools')
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
dest=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
frames=0
def tick(dt):
 global frames
 frames+=1
 if frames==60:tabs.spawn_registered_tab_by_id('VRLStylizedTools')
 if frames<210:return
 try:
  assert snapshot()==saved
  assert before==states(),(before,states())
  lines=(dest/'Logs/SplitTest.log').read_text(errors='ignore').splitlines()
  names=next(l for l in reversed(lines) if 'VRLSplit ' in l and '/Engine/Transient.TextureRenderTarget2D_' in l).split()[-2:]
  shadow='VRLShadowTest' in u.SystemLibrary.get_command_line()
  if 'VRLClip=' in u.SystemLibrary.get_command_line():
   import re
   samples=[tuple(map(int,match.groups())) for l in lines if (match:=re.search(r'VRLClip frame=.*synced=(\d+)/(\d+) moved=(\d+) locked=(\d+)',l))]
   assert len(samples)==4 and all(a==b and a>0 for a,b,_,_ in samples),samples
   assert samples[1][2]>0 and all(not m and lock for a,b,m,lock in samples[2:]),samples
   assert any('VRLClip stopped copies=0' in l for l in lines)
   assert not any('Ensure condition failed' in l for l in lines)
  elif shadow:
   assert not any('Ensure condition failed' in l and 'IsComponentTickEnabled' in l for l in lines)
   assert not any('VRLShadow frozen=0 ' in l for l in lines)
  values=[]
  for n,title in zip(names,['Before','After']):
   rt=u.find_object(None,n)
   assert rt,n
   u.RenderingLibrary.export_render_target(w,rt,str(dest),('Clip' if 'VRLClip=' in u.SystemLibrary.get_command_line() else 'Shadow' if shadow else 'Split')+title+'.exr')
   sx=rt.get_editor_property('size_x')
   sy=rt.get_editor_property('size_y')
   values.append([u.RenderingLibrary.read_render_target_pixel(w,rt,x*sx//30,y*sy//30).r for x in range(8,23) for y in range(3,19)])
  delta=max(abs(a-b) for a,b in zip(*values))
  u.log('VRLSplit max difference '+str(delta))
  assert delta>5,delta
  u.log('VRLSplit GPU PASS')
 finally:
  u.unregister_slate_post_tick_callback(handle)
  tabs.close_tab_by_id('VRLStylizedTools')
  u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
