"""Create the optional depth-based studio backdrop once."""
import unreal as u
m=u.MaterialEditingLibrary
path='/VRLStylized/Core/M_VRLStudioBackground'
mat=u.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else None
if not mat:
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_VRLStudioBackground','/VRLStylized/Core',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location',u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    def add(cls,x,y):
        return m.create_material_expression(mat,cls,x,y)
    scene=add(u.MaterialExpressionSceneTexture,-950,0)
    scene.set_editor_property('scene_texture_id',u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    depth=add(u.MaterialExpressionSceneDepth,-950,250)
    uv=add(u.MaterialExpressionScreenPosition,-950,500)
    cutoff=add(u.MaterialExpressionScalarParameter,-950,750)
    cutoff.set_editor_property('parameter_name','DistanceCm')
    cutoff.set_editor_property('default_value',500.)
    node=add(u.MaterialExpressionCustom,-380,0)
    pins=[]
    wires=dict(SceneRGB=scene,DepthCm=depth,ScreenUV=uv,StartCm=cutoff)
    for name in wires:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    node.set_editor_property('inputs',pins)
    node.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property('code',"""
float y = saturate(ScreenUV.y);
float3 sky = lerp(float3(.32,.4,.51),float3(.74,.8,.81),smoothstep(0,.64,y));
float3 bg = lerp(sky,float3(.41,.39,.38),smoothstep(.62,.68,y));
return lerp(SceneRGB.rgb,bg,smoothstep(StartCm,StartCm*1.05,DepthCm));
""")
    for name,src in wires.items():
        assert m.connect_material_expressions(src,'',node,name),name
    assert m.connect_material_property(node,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    m.recompile_material(mat)
    u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
    assert u.EditorAssetLibrary.save_loaded_asset(mat,False)
    u.log('VRLE Background saved')
