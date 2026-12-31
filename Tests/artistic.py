import unreal as u
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
r=u.RenderingLibrary
rt=r.create_render_target2d(w,32,32)
src=u.load_asset('/VRLStylized/Core/MI_VRLBodySkin')
dyn=u.MaterialLibrary.create_dynamic_material_instance(w,src)
u.SystemLibrary.execute_console_command(w,'AssetCompilingManager.FinishAll')
for k in ('Fill','Scatter','Transmission','LineWidth'):
    dyn.set_scalar_parameter_value(k,0)
dyn.set_scalar_parameter_value('ShadowOverride',1)
dyn.set_vector_parameter_value('ArtShadow',u.LinearColor(.37,.22,.49,1))
for mode in (0,1,2):
    dyn.set_scalar_parameter_value('SkinMode',mode)
    for t in (-2,2):
        dyn.set_scalar_parameter_value('Threshold',t)
        r.draw_material_to_render_target(w,rt,dyn)
        c=r.read_render_target_raw_pixel(w,rt,16,16)
        u.log('VRLC '+str(mode)+' '+str(c))
        assert c.r>.95 if t<0 else (abs(c.r-.37)<.01 if mode else abs(c.r-.28)<.02)
u.log('VRLC Artistic PASS')
