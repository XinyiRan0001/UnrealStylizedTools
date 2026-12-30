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

hair_mesh=comp(front)
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,hair_mesh.get_material(0))
hair_mesh.set_material(0,dyn)
dyn.set_vector_parameter_value('GlowColor',u.LinearColor(.02,.6,1,1))
dyn.set_scalar_parameter_value('GlowPower',3.)
assert dyn.get_scalar_parameter_value('GlowPower')==3.
edge.set_editor_property('stylized_bloom',True)
post=edge.get_component_by_class(u.PostProcessComponent)
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
frames=0
views=['Warm','Warm2','Warm3','Warm4','Baseline','Surface','Halo','Default','Wide','WideStable','Zero','Scene','Combined','Stack','Off']
def tick(dt):
 global frames
 frames+=1
 i=frames//55
 try:
  if i>=len(views):
   assert all((dest/('Bloom'+v+'.png')).exists() for v in views)
   u.log('VRLBloom PASS')
   return
  name=views[i]
  if frames%55==5:
   if name=='Surface':
    dyn.set_scalar_parameter_value('GlowEnabled',1.)
    edge.set_editor_property('stylized_bloom',False)
   if name=='Halo':edge.set_editor_property('stylized_bloom',True)
   if name=='Wide':edge.set_editor_property('bloom_radius',32.)
   if name=='Zero':dyn.set_scalar_parameter_value('GlowContribution',0.)
   if name=='Scene':edge.set_editor_property('emission_only',False)
   if name=='Combined':
    dyn.set_scalar_parameter_value('GlowContribution',1.)
    edge.set_editor_property('emission_only',True)
    for key in ('inner_outline','screen_rim','hair_transparency','contact_shadow'):edge.set_editor_property(key,True)
   if name=='Off':
    for key in ('inner_outline','screen_rim','hair_transparency','contact_shadow','stylized_bloom'):edge.set_editor_property(key,False)
  if frames%55==30:
   blend=post.get_editor_property('settings').get_editor_property('weighted_blendables').get_editor_property('array')
   if name in ('Halo','Scene','Wide','Zero'):assert len(blend)==4,len(blend)
   if name in ('Surface','Off'):assert not post.get_editor_property('enabled')
   u.log('VRLBloom '+name+' '+str(len(blend)))
   u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Bloom'+name+'.png')),delay=0.0)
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
