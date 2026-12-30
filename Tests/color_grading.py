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
for a in sub.get_all_level_actors():
 if isinstance(a,u.VRLInnerOutline):sub.destroy_actor(a)
edge=sub.spawn_actor_from_class(u.VRLInnerOutline,u.Vector(),transient=True)
sub.set_selected_level_actors([])


u.SystemLibrary.execute_console_command(w,'r.EyeAdaptationQuality 0')
edge.set_editor_property('color_grading',True)
assert edge.get_editor_property('character_only')
front.set_editor_property('tags',['GradeTest'])
post=edge.get_component_by_class(u.PostProcessComponent)
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
frames=0
looks=['Neutral','Anime','Pastel','Sunset','Night','Cinematic']
views=['Warm','Warm2','Warm3','Warm4','Warm5']+looks+['Zero','Whole','EmptyWarm','Empty','HairWarm','Hair','Reset','StackWarm','Stack','Off']
def tick(dt):
 global frames
 frames+=1
 i=frames//55
 try:
  if i>=len(views):
   assert all((dest/('Grade'+v+'.png')).exists() for v in views)
   u.log('VRLGrade PASS')
   return
  name=views[i]
  if frames%55==5:
   if name in looks:
    edge.apply_grade_preset(looks.index(name))
    assert abs(edge.get_editor_property('grade_exposure')-[0,.16,.32,.25,-.85,.12][looks.index(name)])<.001
   if name=='Zero':edge.set_editor_property('grade_strength',0.)
   if name=='Whole':
    edge.apply_grade_preset(4)
    edge.set_editor_property('character_only',False)
   if name=='EmptyWarm':
    edge.set_editor_property('character_layers',['NoMatchingLayer'])
    edge.set_editor_property('character_only',True)
   if name=='HairWarm':edge.set_editor_property('character_layers',['GradeTest'])
   if name=='Reset':
    edge.apply_grade_preset(0)
    assert str(edge.get_editor_property('character_layers')[0])=='GradeTest'
   if name=='StackWarm':
    edge.set_editor_property('character_layers',[])
    for key in ('inner_outline','screen_rim','hair_transparency','contact_shadow','stylized_bloom'):edge.set_editor_property(key,True)
    edge.apply_grade_preset(4)
   if name=='Off':
    for key in ('inner_outline','screen_rim','hair_transparency','contact_shadow','stylized_bloom','color_grading'):edge.set_editor_property(key,False)
  if frames%55==30:
   blend=post.get_editor_property('settings').get_editor_property('weighted_blendables').get_editor_property('array')
   if name in looks or name in ('Whole','Hair','Empty'):assert len(blend)==1
   if name in ('Zero','Off'):assert not post.get_editor_property('enabled')
   if name=='Stack':assert len(blend)==11
   u.log('VRLGrade '+name+' '+str(len(blend)))
   u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Grade'+name+'.png')),delay=0.0)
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
