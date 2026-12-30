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
def instance(c):
 mi=u.MaterialLibrary.create_dynamic_material_instance(w,c.get_material(0))
 c.set_material(0,mi)
 return mi
face=instance(mesh)
bangs=[instance(comp(a)) for a in hair if a.get_actor_label()!='middleHair']
for mi in bangs:
 mi.set_scalar_parameter_value('BrowRole',1.)
 mi.set_scalar_parameter_value('BrowOpacity',1.)
def setface(**params):
 for k,v in params.items():face.set_scalar_parameter_value(k,float(v))
setface(BrowRole=2,BrowDistance=.5,BrowFade=0,BrowSource=0,Brow00=0,Brow01=0,Brow02=0,Brow03=0)
face.set_vector_parameter_value('BrowTint',u.LinearColor(0.,4.,0.,1.))
edge.set_editor_property('hair_transparency',True)
cap=edge.get_component_by_class(u.SceneCaptureComponent2D)
post=edge.get_component_by_class(u.PostProcessComponent)
u.log('VRLBrow config '+str(cap.get_editor_property('texture_target'))+' '+str(post.get_editor_property('enabled')))
tabs=u.get_editor_subsystem(u.EditorUtilitySubsystem)
tabs.spawn_registered_tab_by_id('VRLStylizedTools')
assert tabs.does_tab_exist('VRLStylizedTools')
frames=0
names=['Warm','Warm2','Warm3','Warm4','Empty','Reveal','Tiny','NoMask','Side','Natural','Off']
def tick(dt):
 global frames
 frames+=1
 i=frames//55
 try:
  if i<len(names):
   name=names[i]
   if frames%55==5:
    if name=='Reveal':setface(Brow00=0,Brow01=.9085,Brow02=.0219,Brow03=.988)
    if name=='Tiny':setface(BrowDistance=.001)
    if name=='NoMask':setface(BrowDistance=.5,BrowSource=1,FeatureMaskSet=0)
    if name=='Side':
     setface(BrowSource=0,BrowFade=1)
     pos=center+u.Vector(30,-21,1)
     editor.set_level_viewport_camera_info(pos,u.MathLibrary.find_look_at_rotation(pos,center+u.Vector(0,0,1)))
    if name=='Natural':
     editor.set_level_viewport_camera_info(center+u.Vector(38,0,1),u.Rotator(0,0,180))
     face.set_vector_parameter_value('BrowTint',u.LinearColor(1.,1.,1.,1.))
     for mi in bangs:mi.set_scalar_parameter_value('BrowOpacity',.65)
    if name=='Off':
     edge.set_editor_property('hair_transparency',False)
     assert not post.get_editor_property('enabled')
   if frames%55==30:
    u.log('VRLBrow '+name)
    u.AutomationLibrary.take_high_res_screenshot(640,640,str(dest/('Brow'+name+'.png')),delay=0.0)
  else:
   assert all((dest/('Brow'+v+'.png')).exists() for v in names)
   u.log('VRLBrow captures complete')
 finally:
  if i>=len(names):
   u.unregister_slate_post_tick_callback(handle)
   tabs.close_tab_by_id('VRLStylizedTools')
   u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
