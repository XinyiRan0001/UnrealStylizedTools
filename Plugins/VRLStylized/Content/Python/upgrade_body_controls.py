from build_toon import *
materials=[]
for name in ('M_VRLBodySkin','M_VRLToon_Auto','M_VRLToon'):
    mat=ue.load_asset(folder+'/'+name)
    node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
    extend_surface(mat,node)
    M.recompile_material(mat)
    materials.append(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
for mat in materials:
    for key,val in dict(BodyShading=0,BodySoftness=.09,Threshold=.25,Softness=.05,SkinAmount=0,Scatter=.18,SkinWidth=.45,Transmission=.4).items():
        assert abs(M.get_material_default_scalar_parameter_value(mat,key)-val)<.00001,(mat,key)
    assert A.save_loaded_asset(mat,False)
    ue.log('VRLBlend upgraded '+mat.get_name())
