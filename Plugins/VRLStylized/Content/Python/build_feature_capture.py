"""Build the masked feature pass without changing the character's main material."""
import unreal as u

lib = u.EditorAssetLibrary
m = u.MaterialEditingLibrary
path = '/VRLStylized/Core/M_VRLFeatureCapture'
if lib.does_asset_exist(path):
    mat=lib.load_asset(path)
    m.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset('M_VRLFeatureCapture','/VRLStylized/Core',u.Material,u.MaterialFactoryNew())
if mat:
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('used_with_skeletal_mesh',True)
    sources={}
    def add(name,cls):
        n=m.create_material_expression(mat,cls,-1200,200*len(sources))
        sources[name]=(n,'')
        return n
    for key in ('Albedo','FeatureMask'):
        n=add(key,u.MaterialExpressionTextureSampleParameter2D)
        n.set_editor_property('parameter_name',key)
        n.set_editor_property('texture',u.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
        if key=='Albedo':
            sources['SourceAlpha']=(n,'A')
        else:
            n.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            n.set_editor_property('texture',u.load_asset('/VRLStylized/Core/T_HairWhite'))
    for key in ('ColorGain','Settings','BoundsA','BoundsB'):
        n=add(key,u.MaterialExpressionVectorParameter)
        n.set_editor_property('parameter_name',key)
        rgba=m.create_material_expression(mat,u.MaterialExpressionAppendVector,-900,200*len(sources))
        assert m.connect_material_expressions(n,'',rgba,'A')
        assert m.connect_material_expressions(n,'A',rgba,'B')
        sources[key]=(rgba,'')
    add('UV',u.MaterialExpressionTextureCoordinate)
    add('NormalWS',u.MaterialExpressionPixelNormalWS)
    def custom(name,links,code,typ,y):
        n=m.create_material_expression(mat,u.MaterialExpressionCustom,-550,y)
        pins=[]
        for key in links:
            pin=u.CustomInput()
            pin.set_editor_property('input_name',key)
            pins.append(pin)
        n.set_editor_property('inputs',pins)
        n.set_editor_property('output_type',typ)
        n.set_editor_property('code',code)
        for key in links:
            src,pin=sources[key]
            assert m.connect_material_expressions(src,pin,n,key),key
        sources[name]=(n,'')
        return n
    coverage=custom('Coverage',['SourceAlpha','FeatureMask','Settings','ColorGain','UV','BoundsA','BoundsB'],"""
if(View.PostVolumeUserFlags!=0x56524D || Settings.x<=0) return 0;
float2 p=frac(float2(UV.x,1-UV.y));
bool inside=(all(p>=BoundsA.xy)&&all(p<BoundsA.zw))||(all(p>=BoundsB.xy)&&all(p<BoundsB.zw));
// Lash and liner atlases often include soft surrounding makeup.
float selector=fmod(Settings.w,4.);
float mask=selector<.5 ? (inside?1:0) : (selector<1.5 ? FeatureMask.r : 1);
float opacity=saturate(SourceAlpha*ColorGain.a);
if(Settings.w>=4.)opacity*=smoothstep(.70,.94,opacity);
return mask*opacity;
""",u.CustomMaterialOutputType.CMOT_FLOAT1,400)
    assert m.connect_material_property(coverage,'',u.MaterialProperty.MP_OPACITY_MASK)
    mat.set_editor_property('opacity_mask_clip_value',.12)
    color=custom('Packed',['Coverage','Settings','ColorGain','Albedo','NormalWS'],"""
float fade=smoothstep(0,max(.001,Settings.z),abs(dot(normalize(NormalWS),Parameters.CameraVector)));
uint opacityCode=(uint)round(saturate(Coverage*Settings.x*fade)*63);
uint gapCode=(uint)round(saturate(log2(max(.001,Settings.y)*1000)/log2(500.))*63);
uint tag=opacityCode+(gapCode<<6);
float3 rgb=saturate(Albedo.rgb*ColorGain.rgb);
float3 packed=round(sqrt(rgb)*127)*16+float3(tag&15,(tag>>4)&15,(tag>>8)&15);
return packed*(View.OneOverPreExposure/2048.);
""",u.CustomMaterialOutputType.CMOT_FLOAT3,0)
    assert m.connect_material_property(color,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    m.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
u.log('VRL feature pass ready')
