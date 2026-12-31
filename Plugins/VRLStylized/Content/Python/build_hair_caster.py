"""Build the capture-only silhouette material for multi-slot hair meshes."""
import unreal as u
m=u.MaterialEditingLibrary
path='/VRLStylized/Core/M_VRLHairCaster'
if not u.EditorAssetLibrary.does_asset_exist(path):
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_VRLHairCaster','/VRLStylized/Core',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('used_with_skeletal_mesh',True)
    gain=m.create_material_expression(mat,u.MaterialExpressionScalarParameter,-700,0)
    gain.set_editor_property('parameter_name','Caster')
    gain.set_editor_property('default_value',1.)
    node=m.create_material_expression(mat,u.MaterialExpressionCustom,-400,0)
    pin=u.CustomInput()
    pin.set_editor_property('input_name','Caster')
    node.set_editor_property('inputs',[pin])
    node.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1)
    node.set_editor_property('code','return View.PostVolumeUserFlags == 0x56524F ? Caster : 0.0;')
    assert m.connect_material_expressions(gain,'',node,'Caster')
    assert m.connect_material_property(node,'',u.MaterialProperty.MP_OPACITY_MASK)
    m.recompile_material(mat)
    assert u.EditorAssetLibrary.save_loaded_asset(mat,False)
u.log('VRLBlend caster ready')
