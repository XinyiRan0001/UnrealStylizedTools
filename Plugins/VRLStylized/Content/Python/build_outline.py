"""Build the per-slot VRL inverted hull overlay."""
import unreal as u
m=u.MaterialEditingLibrary
a=u.EditorAssetLibrary
folder='/Game/VRL'
path=folder+'/M_VRLOutline'
if a.does_asset_exist(path):
    raise RuntimeError('Existing outline kept.')
mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_VRLOutline',folder,u.Material,u.MaterialFactoryNew())
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('two_sided',True)
mat.set_editor_property('translucency_pass',u.MaterialTranslucencyPass.MTP_BEFORE_DOF)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('used_with_skeletal_mesh',True)
def add(cls,x,y):
    return m.create_material_expression(mat,cls,x,y)
def scalar(key,value,y):
    n=add(u.MaterialExpressionScalarParameter,-1150,y)
    n.set_editor_property('parameter_name',key)
    n.set_editor_property('default_value',value)
    return n
def custom(inputs,code,output,kind,y):
    node=add(u.MaterialExpressionCustom,-500,y)
    pins=[]
    for key in inputs:
        p=u.CustomInput()
        p.set_editor_property('input_name',key)
        pins.append(p)
    node.set_editor_property('inputs',pins)
    node.set_editor_property('output_type',kind)
    node.set_editor_property('code',code)
    for k,v in inputs.items():
        assert m.connect_material_expressions(v,'',node,k),k
    assert m.connect_material_property(node,'',output)
color=add(u.MaterialExpressionVectorParameter,-500,-550)
color.set_editor_property('parameter_name','OutlineColor')
color.set_editor_property('default_value',u.LinearColor(.0807,.045,.12,1))
assert m.connect_material_property(color,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
width=scalar('OutlineWidth',.9,520)
custom(dict(SignValue=add(u.MaterialExpressionTwoSidedSign,-1150,-400),Strength=scalar('OutlineOpacity',1.,-200),WidthPx=width),
       'return (SignValue < 0 && WidthPx > 0) ? saturate(Strength) : 0;',u.MaterialProperty.MP_OPACITY,u.CustomMaterialOutputType.CMOT_FLOAT1,-220)
custom(dict(N=add(u.MaterialExpressionVertexNormalWS,-1150,50),WidthPx=width),
       """
float3 P = GetTranslatedWorldPosition(Parameters);
float4 clipPos = mul(float4(P,1),ResolvedView.TranslatedWorldToClip);
float4 projected = mul(float4(N,0),ResolvedView.TranslatedWorldToClip);
float2 dir = projected.xy - projected.w * clipPos.xy / max(.001,clipPos.w);
float2 size = View.ViewSizeAndInvSize.xy;
dir *= size;
dir /= max(length(dir), .0001);
float2 offset = 2 * max(0,WidthPx) * max(0,clipPos.w) * dir / size;
return mul(float4(offset,0,0),ResolvedView.ClipToTranslatedWorld).xyz;
""",u.MaterialProperty.MP_WORLD_POSITION_OFFSET,u.CustomMaterialOutputType.CMOT_FLOAT3,200)
m.recompile_material(mat)
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert a.save_loaded_asset(mat,False)
u.log('VRLC Outline saved')

