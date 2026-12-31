"""Build the optional Neutral response used by the Unity Style Preset."""
from pathlib import Path
import unreal as u
lib=u.MaterialEditingLibrary
name='M_VRLNeutral'
folder='/VRLStylized/Core'
path=folder+'/'+name
if u.EditorAssetLibrary.does_asset_exist(path):
    mat=u.load_asset(path)
    lib.delete_all_material_expressions(mat)
else:
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
mat.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
mat.set_editor_property('blendable_location',u.BlendableLocation.BL_SCENE_COLOR_BEFORE_BLOOM)
# The custom code handles scene pre-exposure explicitly on both sides.
mat.set_editor_property('disable_pre_exposure_scale',True)
def add(cls,x,y):
    return lib.create_material_expression(mat,cls,x,y)
scene=add(u.MaterialExpressionSceneTexture,-850,0)
scene.set_editor_property('scene_texture_id',u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
ev=add(u.MaterialExpressionEyeAdaptation,-850,300)
node=add(u.MaterialExpressionCustom,-400,0)
pins=[]
for key in ['SceneRGB','ExposureScale']:
    pin=u.CustomInput()
    pin.set_editor_property('input_name',key)
    pins.append(pin)
node.set_editor_property('inputs',pins)
node.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property('code',(Path(__file__).resolve().parents[2]/'Shaders/Neutral.ush').read_text())
assert lib.connect_material_expressions(scene,'',node,'SceneRGB')
assert lib.connect_material_expressions(ev,'',node,'ExposureScale')
assert lib.connect_material_property(node,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat)
assert u.EditorAssetLibrary.save_loaded_asset(mat,False)
