"""Build VRL screen-space inner outline passes, then update the Toon normal capture branch."""
from build_toon import *
import sys

def build_pass(stage,name):
    path=folder+'/'+name
    if A.does_asset_exist(path):
        mat=ue.load_asset(path)
        M.delete_all_material_expressions(mat)
    else:
        mat=create(path,ue.Material,ue.MaterialFactoryNew())
    mat.set_editor_property('material_domain',ue.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location',ue.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)
    mat.set_editor_property('blendable_priority',77 if stage==5 else 78 if stage==4 else 79 if stage==3 else 80+stage)
    mat.set_editor_property('disable_pre_exposure_scale',True)
    if stage<2:mat.set_editor_property('user_scene_texture',['VRLNormalsX','VRLNormalsY'][stage])
    bloom_names=['VRLBright','VRLBlurX','VRLBlurY']
    if 6<=stage<=8:
        mat.set_editor_property('user_scene_texture',bloom_names[stage-6])
        mat.set_editor_property('user_texture_divisor',ue.IntPoint(2,2))
    inputs={}
    def add(cls):
        return M.create_material_expression(mat,cls,-1100,len(inputs)*200)
    def vector(key,alpha,val):
        n=add(ue.MaterialExpressionVectorParameter)
        n.set_editor_property('parameter_name',key)
        n.set_editor_property('default_value',ue.LinearColor(*val))
        inputs[key]=(n,'')
        inputs[alpha]=(n,'A')
    def scene(key,kind):
        n=add(ue.MaterialExpressionSceneTexture)
        n.set_editor_property('scene_texture_id',kind)
        inputs[key]=(n,'')
    scene('DepthInput',ue.SceneTextureId.PPI_SCENE_DEPTH)
    if stage==10:
        scene('Scene',ue.SceneTextureId.PPI_POST_PROCESS_INPUT0)
        vector('GradeTone','GradeStrength',(0,0,0,1))
        vector('GradeBalance','CharacterOnly',(0,0,0,1))
        for band in ('GradeShadows','GradeMidtones','GradeHighlights'):
            vector(band,band+'Alpha',(1,1,1,1))
        n=add(ue.MaterialExpressionTextureObjectParameter)
        n.set_editor_property('parameter_name','OutlineBuffer')
        n.set_editor_property('texture',linear_texture('T_HairWhite'))
        n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        inputs['OutlineBuffer']=(n,'')
    elif stage>=6:
        vector('BloomSettings','BloomSoftness',(.5,.8,16,.5))
        if stage in (6,9):
            scene('Scene',ue.SceneTextureId.PPI_POST_PROCESS_INPUT0)
        if stage==6:
            n=add(ue.MaterialExpressionTextureObjectParameter)
            n.set_editor_property('parameter_name','EmissionBuffer')
            n.set_editor_property('texture',linear_texture('T_HairWhite'))
            n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            inputs['EmissionBuffer']=(n,'')
            n=add(ue.MaterialExpressionScalarParameter)
            n.set_editor_property('parameter_name','EmissionOnly')
            n.set_editor_property('default_value',1.)
            inputs['EmissionOnly']=(n,'')
        else:
            n=add(ue.MaterialExpressionUserSceneTexture)
            n.set_editor_property('user_scene_texture',bloom_names[stage-7])
            inputs['BloomInput']=(n,'')
        if stage==9:vector('GlowTint','GlowAlpha',(1,1,1,1))
    elif stage in (0,3,4,5):
        n=add(ue.MaterialExpressionTextureObjectParameter)
        n.set_editor_property('parameter_name','OutlineBuffer')
        n.set_editor_property('texture',linear_texture('T_HairWhite'))
        n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        inputs['OutlineBuffer']=(n,'')
    else:
        n=add(ue.MaterialExpressionUserSceneTexture)
        n.set_editor_property('user_scene_texture',['VRLNormalsX','VRLNormalsY'][stage-1])
        inputs['NormalInput']=(n,'')
    if stage==4:
        n=add(ue.MaterialExpressionTextureObjectParameter)
        n.set_editor_property('parameter_name','FeatureBuffer')
        n.set_editor_property('texture',linear_texture('T_HairWhite'))
        n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        inputs['FeatureBuffer']=(n,'')
        scene('Scene',ue.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    elif stage==5:
        scene('Scene',ue.SceneTextureId.PPI_POST_PROCESS_INPUT0)
        vector('ContactSettings','ContactSoftness',(4.5,6.5,.15,.8))
        vector('ContactTint','ContactStrength',(.62,.48,.75,.42))
        vector('ContactLight','ProtectFace',(0,0,0,1))
    elif stage==3:
        scene('Scene',ue.SceneTextureId.PPI_POST_PROCESS_INPUT0)
        vector('RimSettings','DepthThreshold',(3,.65,.6,.015))
        vector('RimDirection','SilhouetteOnly',(.707,.707,0,1))
        vector('RimColor','ColorAlpha',(1,.84,.72,1))
        vector('RimLightWS','LightAlpha',(0,0,0,1))
    elif stage<2:vector('FilterSettings','DepthLimit',(0,3,.422618,.015))
    elif stage==2:
        scene('Scene',ue.SceneTextureId.PPI_POST_PROCESS_INPUT0)
        vector('EdgeSettings','DebugMode',(.5,.5,1,0))
        vector('InnerInk','Opacity',(.0049,.00271,.00719,.75))
    node=M.create_material_expression(mat,ue.MaterialExpressionCustom,-440,0)
    pins=[]
    for key in inputs:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    node.set_editor_property('inputs',pins)
    node.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT3)
    code=(Path(__file__).resolve().parents[2]/'Shaders'/('StylizedGrade.ush' if stage==10 else 'Bloom.ush' if stage>=6 else 'ContactShadow.ush' if stage==5 else 'BrowReveal.ush' if stage==4 else 'ScreenRim.ush' if stage==3 else 'InnerOutline.ush')).read_text()
    node.set_editor_property('code',f'#define VRL_STAGE {stage}\n'+code)
    for key,(src,out) in inputs.items():
        assert M.connect_material_expressions(src,out,node,key),key
    assert M.connect_material_property(node,'',ue.MaterialProperty.MP_EMISSIVE_COLOR)
    M.recompile_material(mat)
    return mat

rim_only='-VRLRimOnly' in ue.SystemLibrary.get_command_line()
brows_only='-VRLBrowsOnly' in ue.SystemLibrary.get_command_line()
grade_only='-VRLGradeOnly' in ue.SystemLibrary.get_command_line()
passes=[]
if not rim_only and not brows_only:
    passes.append(build_pass(10,'M_VRLStylizedGrade'))
if not grade_only:
    if not brows_only:passes.append(build_pass(3,"M_VRLScreenRim"))
    if not rim_only:passes.append(build_pass(4,'M_VRLBrowReveal'))
    if not rim_only and not brows_only:
        passes.extend(build_pass(i,'M_VRLBloom'+key) for i,key in enumerate(('Extract','X','Y','Add'),6))
        passes.append(build_pass(5,"M_VRLContactShadow"))
        passes.extend(build_pass(i,n) for i,n in enumerate(('M_VRLNormalX','M_VRLNormalY','M_VRLInnerEdges')))
    if '-VRLPassesOnly' not in ue.SystemLibrary.get_command_line():
        for name in ('M_VRLToon','M_VRLToon_Auto','M_VRLBodySkin'):
            if rim_only and name!='M_VRLBodySkin':continue
            mat=ue.load_asset(folder+'/'+name)
            node=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_EMISSIVE_COLOR)
            extend_surface(mat,node)
            M.recompile_material(mat)
            passes.append(mat)
ue.SystemLibrary.execute_console_command(ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAll')
for mat in passes:
    assert A.save_loaded_asset(mat,False)
    ue.log('VRLEdge saved '+mat.get_name())
