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
edge.set_editor_property('screen_rim',True)
cap=edge.get_component_by_class(u.SceneCaptureComponent2D)
post=edge.get_component_by_class(u.PostProcessComponent)
u.log('VRLRim config '+str(cap.get_editor_property('texture_target'))+' '+str(post.get_editor_property('enabled')))
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
assert post.get_editor_property('enabled')
mode=u.VRLRimDirection
sun=sub.spawn_actor_from_class(u.DirectionalLight,center+u.Vector(0,0,300),transient=True)
lights=[a.get_component_by_class(u.DirectionalLightComponent) for a in sub.get_all_level_actors() if isinstance(a,u.DirectionalLight)]
u.log('VRLRim lights '+str([l.get_editor_property('intensity') for l in lights]))
sun.get_component_by_class(u.DirectionalLightComponent).set_intensity(0)
sub.set_selected_level_actors([])
frames=0
views=['Warm','Warm2','Warm3','Warm4','Warm5','Right','Top','All','Internal','SunWarm','MainA','MainB','Both','Debug','Default','Off']
def tick(dt):
 global frames
 frames+=1
 i=frames//55
 try:
  if i<len(views):
   name=views[i]
   if frames%55==5:
    if i==0:
     edge.set_editor_property('rim_direction',mode.MANUAL)
     edge.set_editor_property('screen_rim_width',8.)
     edge.set_editor_property('screen_rim_intensity',1.5)
     edge.set_editor_property('screen_rim_color',u.LinearColor(0.,1.,1.,1.))
     edge.set_editor_property('rim_angle',0.)
    if name=='Top':edge.set_editor_property('rim_angle',90.)
    if name=='All':edge.set_editor_property('rim_direction',mode.ALL_SIDES)
    if name=='Internal':edge.set_editor_property('silhouette_only',False)
    if name=='SunWarm':
     sun.get_component_by_class(u.DirectionalLightComponent).set_intensity(max(l.get_editor_property('intensity') for l in lights)+1)
     edge.set_editor_property('silhouette_only',True)
     edge.set_editor_property('rim_direction',mode.MAIN_LIGHT)
     sun.set_actor_rotation(u.Rotator(0,0,90),False)
    if name=='MainA':sun.set_actor_rotation(u.Rotator(0,0,90),False)
    if name=='MainB':sun.set_actor_rotation(u.Rotator(0,0,-90),False)
    if name=='Both':edge.set_editor_property('inner_outline',True)
    if name=='Debug':edge.set_editor_property('debug_view',u.VRLEdgeView.DEPTH_EDGES)
    if name=='Default':
     sub.destroy_actor(sun)
     edge.set_editor_property('inner_outline',False)
     edge.set_editor_property('screen_rim_width',3.)
     edge.set_editor_property('screen_rim_intensity',.65)
     edge.set_editor_property('screen_rim_color',u.LinearColor(1,.84,.72,1))
    if name=='Off':
     edge.set_editor_property('screen_rim',False)
     assert not post.get_editor_property('enabled')
   if frames%55==30:
    if name in ['Right','Top','MainA','MainB','Both']:
     mi=post.get_editor_property('settings').get_editor_property('weighted_blendables').get_editor_property('array')[0].get_editor_property('object')
     if name in ('MainA','MainB'):
      assert abs(mi.get_vector_parameter_value('RimLightWS').g+sun.get_actor_forward_vector().y)<.01
     u.log('VRLRim data '+name+' '+str(mi.get_vector_parameter_value('RimDirection'))+' '+str(mi.get_vector_parameter_value('RimLightWS'))+' '+str(sun.get_actor_forward_vector()))
    u.log('VRLRim '+name)
    u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Rim'+name+'.png')),delay=0.0)
  else:
   assert all((dest/('Rim'+v+'.png')).exists() for v in views)
   u.log('VRLRim PASS')
 finally:
  if i>=len(views):
   u.unregister_slate_post_tick_callback(handle)
   tabs.close_tab_by_id('VRLStylizedTools')
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
