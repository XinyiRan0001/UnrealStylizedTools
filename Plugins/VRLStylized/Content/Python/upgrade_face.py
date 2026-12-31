from build_toon import *
path='/VRLStylized/Core/T_VRLFaceSDF'
if not A.does_asset_exist(path):
    task=ue.AssetImportTask()
    task.filename=str((Path(__file__).resolve().parents[2]/'Resources/T_VRLFaceSDF.tga'))
    task.destination_path='/VRLStylized/Core'
    task.automated=True
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex=ue.load_asset(path)
    tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('srgb',False)
    tex.set_editor_property('address_x',ue.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y',ue.TextureAddress.TA_CLAMP)
    assert A.save_loaded_asset(tex,False)
mat=ue.load_asset('/VRLStylized/Core/M_VRLBodySkin')
node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
shader=Path(__file__).resolve().parents[2]/'Shaders/BodySkin.ush'
code=node.get_editor_property('code').split('// Unity Toon 7')[0]+shader.read_text(encoding='utf-8-sig')
extend_face(mat,node)
node.set_editor_property('code',code)
extend_surface(mat,node)
M.recompile_material(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert 'FaceWidth' in map(str,M.get_scalar_parameter_names(mat))
assert A.save_loaded_asset(mat,False)
ue.log('VRLF face graph saved')
