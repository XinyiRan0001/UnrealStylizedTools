"""Run unattended on /Engine/Maps/Entry with -RenderOffscreen."""
import unreal as u
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary
center=u.Vector(0,0,8500)
def spawn(cls,x):
    return actors.spawn_actor_from_class(cls,center+u.Vector(x,0,0),u.Rotator(0,0,180),transient=True)
def cube(x,scale):
    actor=spawn(u.StaticMeshActor,x)
    part=actor.get_component_by_class(u.StaticMeshComponent)
    part.set_mobility(u.ComponentMobility.MOVABLE)
    part.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cube'))
    actor.set_actor_scale3d(u.Vector(scale,scale,scale))
    return actor,part
target,mesh=cube(0,1.)
# Test an imported-style empty parent far from the mesh pivot.
root=spawn(u.StaticMeshActor,600)
root.get_component_by_class(u.StaticMeshComponent).set_mobility(u.ComponentMobility.MOVABLE)
keep=u.AttachmentRule.KEEP_WORLD
target.attach_to_actor(root,'None',keep,keep,keep,False)
sun=spawn(u.DirectionalLight,350)
key=sun.get_component_by_class(u.DirectionalLightComponent)
key.set_mobility(u.ComponentMobility.MOVABLE)
key.set_intensity(1.)
key.set_light_color(u.LinearColor(1,1,1,1))
key.set_cast_shadows(True)
rig=u.VRLLightingController.add_to_key(sun)
for k,v in dict(accents=False,shadow_focus=root,shadow_width=240.,shadow_reach=400.,shadow_bias=.4,shadow_softness=1.,real_time_cast_shadow=False).items():
    rig.set_editor_property(k,v)
cam=spawn(u.SceneCapture2D,240)
cap=cam.get_component_by_class(u.SceneCaptureComponent2D)
rt=r.create_render_target2d(world,128,128,u.TextureRenderTargetFormat.RTF_RGBA16F)
cap.set_editor_property('texture_target',rt)
cap.set_editor_property('capture_every_frame',False)
cap.set_editor_property('capture_source',u.SceneCaptureSource.SCS_SCENE_COLOR_HDR)
cap.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
cap.set_editor_property('show_flag_settings',[u.EngineShowFlagsSetting(show_flag_name=k,enabled=False) for k in ('Atmosphere','Fog','Cloud','SkyLighting','TemporalAA','MotionBlur','PostProcessing')])
cap.show_only_actor_components(target)
mesh.set_custom_primitive_data_float(17,50.)
mesh.set_custom_primitive_data_float(20,1.)
plain=u.load_asset('/Engine/EngineResources/WhiteSquareTexture')
mpc=u.load_asset('/VRLStylized/Core/MPC_VRLLighting')
def configure(name,match=0,face=0,clean=1):
    d=u.MaterialLibrary.create_dynamic_material_instance(world,u.load_asset('/VRLStylized/Core/M_VRL'+name))
    mesh.set_material(0,d)
    for k,v in dict(Albedo=plain,BaseTint=(1,1,1),ShadowTint=(.25,.5,.75),Style=0,
                    Threshold=.25,Softness=.05,SkinMode=0,BodyShading=match,FaceWeight=face,
                    FaceEnabled=1,FaceClean=clean,FaceWidth=3,FaceHeight=3,FaceDepth=-.5,FaceShiftX=0,FaceShiftY=0,
                    FaceOffset=3,FaceMatchShadow=1,CelStrength=1,RampStrength=0,KeyStrength=1,Fill=0,
                    LineWidth=0,SpecularStrength=0,RimStrength=0,AmbientStrength=0,FringeEnabled=0,
                    HairEnabled=0,SkinAmount=0,MatCapEnabled=0,SocketFill=0,GlowEnabled=0,
                    StylizedSpecular=0,ClothEnabled=0,PaintEnabled=0,NormalSmooth=0).items():
        if isinstance(v,tuple):d.set_vector_parameter_value(k,u.LinearColor(*v,1))
        elif isinstance(v,u.Texture):d.set_texture_parameter_value(k,v)
        else:d.set_scalar_parameter_value(k,float(v))
u.SystemLibrary.execute_console_command(world,'AssetCompilingManager.FinishAll')
def lamp(cls,component,color,power):
    a=spawn(cls,150)
    l=a.get_component_by_class(component)
    l.set_mobility(u.ComponentMobility.MOVABLE)
    l.set_light_color(u.LinearColor(*color,1))
    l.set_intensity(power)
    if cls!=u.DirectionalLight:l.set_attenuation_radius(450.)
    l.set_visibility(False)
    return a,l
pa,point=lamp(u.PointLight,u.PointLightComponent,(1,0,0),8.)
sa,spot=lamp(u.SpotLight,u.SpotLightComponent,(0,1,0),8.)
da,sun2=lamp(u.DirectionalLight,u.DirectionalLightComponent,(0,0,1),.6)
cases=['Toon']*6+['Toon_Auto','BodySkin','Toon']
samples=[]
frames=0
def tick(dt):
    global frames
    frames+=1
    if frames<40 or frames%12:return
    i=(frames-48)//12
    done=False
    try:
        if i:
            cap.capture_scene()
            pixel=r.read_render_target_raw_pixel(world,rt,64,64,False)
            samples.append(tuple(round(x,3) for x in (pixel.r,pixel.g,pixel.b)))
            origin=u.MaterialLibrary.get_vector_parameter_value(world,mpc,'ExtraSettings')
            u.log('VRLExtra '+str((i-1,samples[-1],origin.r)))
        if i==len(cases):
            done=True
            base,red,both,away,far,blue,auto,body,end=samples
            assert abs(base[0]-1)<.04 and base==end
            assert red[0]>base[0]+.1 and red[1:]==base[1:]
            assert both[1]>red[1]+.1 and both[0]==red[0]
            assert away==red and far==base
            for result in (blue,auto,body):
                assert result[2]>1.45 and abs(result[0]-1)<.05,result
            u.log('VRLExtra GPU PASS')
        else:
            configure(cases[i],2)
            point.set_visibility(1<=i<=4)
            spot.set_visibility(i in (2,3))
            sun2.set_visibility(5<=i<=7)
            if i==3:sa.set_actor_rotation(u.Rotator(0,0,0),False)
            if i==4:point.set_attenuation_radius(50.)
    except Exception:
        done=True
        raise
    finally:
        if done:
            u.unregister_slate_post_tick_callback(handle)
            u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle=u.register_slate_post_tick_callback(tick)
