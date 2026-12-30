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
editor.set_level_viewport_camera_info(center+u.Vector(38,0,1),u.Rotator(0,0,180))
sub.set_selected_level_actors([])
edge=sub.spawn_actor_from_class(u.VRLInnerOutline,u.Vector(),transient=True)
sub.set_selected_level_actors([])
edge.set_editor_property('inner_outline',True)
cap=edge.get_component_by_class(u.SceneCaptureComponent2D)
post=edge.get_component_by_class(u.PostProcessComponent)
u.log('VRLEdge config '+str(cap.get_editor_property('texture_target'))+' '+str(post.get_editor_property('enabled')))
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
frames=0
views=[('Warm',u.VRLEdgeView.FINAL,False),('Warm2',u.VRLEdgeView.DEPTH_EDGES,True),('Raw',u.VRLEdgeView.NORMAL_EDGES,False),('Smooth',u.VRLEdgeView.NORMAL_EDGES,True),('Depth',u.VRLEdgeView.DEPTH_EDGES,True),('Combined',u.VRLEdgeView.COMBINED_EDGES,True),('Final',u.VRLEdgeView.FINAL,True),('RawAgain',u.VRLEdgeView.NORMAL_EDGES,False),('SmoothAgain',u.VRLEdgeView.NORMAL_EDGES,True)]
def tick(dt):
 global frames
 frames+=1
 i=frames//50
 try:
  if i<len(views):
   name,mode,smooth=views[i]
   if frames%50==5:
    edge.set_editor_property('debug_view',mode)
    edge.set_editor_property('smooth_normal_outline',smooth)
   if frames%50==25:
    u.log('VRLEdge screenshot '+name)
    u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Edge'+name+'.png')),delay=0.0)
  else:
   edge.set_editor_property('inner_outline',False)
   assert not post.get_editor_property('enabled')
   assert all((dest/('Edge'+v[0]+'.png')).exists() for v in views)
   u.log('VRLEdge complete')
 finally:
  if i>=len(views):
   u.unregister_slate_post_tick_callback(handle)
   tabs.close_tab_by_id('VRLStylizedTools')
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
