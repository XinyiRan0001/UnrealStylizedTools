"""Upgrade generated masters without writing to material instances."""
from build_toon import *
updated=[]
for name in ('M_VRLBodySkin','M_VRLToon','M_VRLToon_Auto'):
    mat=ue.load_asset(folder+'/'+name)
    n=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
    code=n.get_editor_property('code')
    if 'float3 cleanSky=' not in code:
        surface=(Path(__file__).resolve().parents[2]/'Shaders/SurfaceColor.ush').read_text()
        start='// Evaluate the scene skylight'
        end='sky=max(sky,0)*View.SkyLightColor.rgb;'
        code=code[:code.index(start)]+surface[surface.index(start):].strip()+code[code.index(end)+len(end):]
        code=code.replace('lightBand),vrlClean);','lightBand)+vrlBase*ambientTint*cleanSky*AmbientStrength,vrlClean);')
        code=code.replace('lit)+ambientTint*sky*AmbientStrength','lit)+ambientTint*cleanSky*AmbientStrength')
    assert code.count('ambientTint*cleanSky*AmbientStrength')==1 and code.count('// Extra start')==1,name
    n.set_editor_property('code',code)
    for x in M.get_inputs_for_material_expression(mat,n):
        if isinstance(x,ue.MaterialExpressionScalarParameter):
            k=str(x.get_editor_property('parameter_name'))
            if k in ('AmbientStrength','Fill'):
                x.set_editor_property('default_value',.5 if k=='AmbientStrength' else 0.)
                ue.log('VRLAmbient default '+name+' '+k)
    M.recompile_material(mat)
    updated.append(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
for mat in updated:
    assert A.save_loaded_asset(mat,False)
    ue.log('VRLAmbient saved '+mat.get_name())
