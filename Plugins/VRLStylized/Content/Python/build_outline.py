"""Build the per-slot VRL inverted hull overlay."""
import unreal as u
m=u.MaterialEditingLibrary
a=u.EditorAssetLibrary
folder='/VRLStylized/Core'
path=folder+'/M_VRLOutline'
existing=a.does_asset_exist(path)
if existing:
    mat=u.load_asset(path)
    if 'DeformationInfluence' in map(str,m.get_scalar_parameter_names(mat)):
        u.log('VRLC Outline already upgraded')
        raise SystemExit(0)
else:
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
    node=m.get_material_property_input_node(mat,output) if existing else add(u.MaterialExpressionCustom,-500,y)
    assert isinstance(node,u.MaterialExpressionCustom)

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
if existing:
    old=m.get_material_property_input_node(mat,u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    assert isinstance(old,u.MaterialExpressionCustom) and 'WidthPx' in old.get_editor_property('code')
    linked=m.get_inputs_for_material_expression(mat,old)
    width=next(x for x in linked if isinstance(x,u.MaterialExpressionScalarParameter))
    normal=next(x for x in linked if isinstance(x,u.MaterialExpressionVertexNormalWS))
else:
    normal=add(u.MaterialExpressionVertexNormalWS,-1150,50)
    color=add(u.MaterialExpressionVectorParameter,-500,-550)
    color.set_editor_property('parameter_name','OutlineColor')
    color.set_editor_property('default_value',u.LinearColor(.0807,.045,.12,1))
    assert m.connect_material_property(color,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    width=scalar('OutlineWidth',.9,520)
    custom(dict(SignValue=add(u.MaterialExpressionTwoSidedSign,-1150,-400),Strength=scalar('OutlineOpacity',1.,-200),WidthPx=width),
           'return (SignValue < 0 && WidthPx > 0) ? saturate(Strength) : 0;',u.MaterialProperty.MP_OPACITY,u.CustomMaterialOutputType.CMOT_FLOAT1,-220)
active=scalar('VRLStrainActive',0.,1400)
active.set_editor_property('use_custom_primitive_data',True)
active.set_editor_property('primitive_data_index',30)
vertex=add(u.MaterialExpressionVertexColor,-1600,1750)
alpha=add(u.MaterialExpressionMultiply,-1150,1750)
alpha.set_editor_property('const_b',1.)
assert m.connect_material_expressions(vertex,'A',alpha,'A')
custom(dict(N=normal,WidthPx=width,StrainAlpha=alpha,SampleFlag=active,
            Influence=scalar('DeformationInfluence',0.,740),MinPx=scalar('OutlineMinWidth',.5,960),MaxPx=scalar('OutlineMaxWidth',4.,1180)),
       """
float3 P = GetTranslatedWorldPosition(Parameters);
float4 clipPos = mul(float4(P,1),ResolvedView.TranslatedWorldToClip);
float4 projected = mul(float4(N,0),ResolvedView.TranslatedWorldToClip);
float2 dir = projected.xy - projected.w * clipPos.xy / max(.001,clipPos.w);
float2 size = View.ViewSizeAndInvSize.xy;
dir *= size;
dir /= max(length(dir), .0001);
float width = max(0,WidthPx);
if (width > 0 && abs(SampleFlag - 8173.0) < .5 && StrainAlpha < .998)
{
    float strain = clamp(round(StrainAlpha*255.0)/127.0-1.0,-1.0,1.0);
    width = lerp(width,clamp(width*(1+strain),min(MinPx,MaxPx),max(MinPx,MaxPx)),saturate(Influence));
}
float2 offset = 2 * width * max(0,clipPos.w) * dir / size;
return mul(float4(offset,0,0),ResolvedView.ClipToTranslatedWorld).xyz;
""",u.MaterialProperty.MP_WORLD_POSITION_OFFSET,u.CustomMaterialOutputType.CMOT_FLOAT3,200)
m.recompile_material(mat)
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
assert {'OutlineWidth','OutlineOpacity','DeformationInfluence','OutlineMinWidth','OutlineMaxWidth'}.issubset(set(map(str,m.get_scalar_parameter_names(mat))))
assert a.save_loaded_asset(mat,False)
u.log('VRLC Outline saved')

