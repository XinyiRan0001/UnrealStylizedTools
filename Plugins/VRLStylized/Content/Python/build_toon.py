"""Run from Tools > Execute Python Script in Unreal Editor."""
from pathlib import Path
import unreal as ue

M = ue.MaterialEditingLibrary
A = ue.EditorAssetLibrary
folder = "/Game/VRL"
master = folder + "/M_VRLToon"
instance = folder + "/MI_VRLToon"


def create(path, cls, factory):
    directory, name = path.rsplit("/", 1)
    asset = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, directory, cls, factory)
    if not asset:
        raise RuntimeError("Could not create " + path)
    return asset


def linear_texture(name):
    path=folder+'/'+name
    if not A.does_asset_exist(path):
        task=ue.AssetImportTask()
        task.filename=str(Path(__file__).resolve().parents[2]/'Resources'/(name+'.tga'))
        task.destination_path=folder
        task.automated=True
        ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        tex=ue.load_asset(path)
        tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
        tex.set_editor_property('srgb',False)
        if name.startswith('T_MatCap'):
            tex.set_editor_property('address_x',ue.TextureAddress.TA_CLAMP)
            tex.set_editor_property('address_y',ue.TextureAddress.TA_CLAMP)
        assert A.save_loaded_asset(tex,False)
    return ue.load_asset(path)


def extend_surface(mat,node):
    values=dict(HairEnabled=0.,HairDirection=(0.,0.,1.),HairColor=(1.,.83,.72),
        HairStrength=.55,HairWidth=.11,HairSoftness=.035,HairPosition=.08,HairBreakup=.018,
        HairSecondary=.18,HairSecondaryOffset=-.28,HairSecondaryColor=(.74,.7,1.),
        HairMask='T_HairWhite',HairFlow='T_HairNeutral',HairFlowStrength=0.,
        HairRing=0.,HairRingColor=(1.,.85,.76),HairRingHeight=.4,HairRingWidth=.09,
        HairRingSoftness=.035,HairRingFollow=.3,HairFollowSun=0.)
    for sample in ('Pearl','Steel','Satin'):
        linear_texture('T_MatCap'+sample)
    values.update(MatCapEnabled=0.,MatCapMap='T_MatCapPearl',MatCapMask='T_HairWhite',
                  MatCapBlend=0.,MatCapIntensity=.5,MatCapTint=(1.,1.,1.),MatCapRotation=0.)
    values.update(StylizedSpecular=0.,SpecTint=(1.,1.,1.),SpecIntensity=.45,
                  SpecSize=.22,SpecFeather=.25,SpecMask='T_HairWhite',SpecFollowSun=0.)
    values.update(HairNormalSmooth=0.,HairCenterHeight=.22,HairCenterDepth=-.50,
                  HairHeightRatio=1.12,HairDepthRatio=1.)
    auto_toon=mat.get_name()=='M_VRLToon_Auto'
    if auto_toon:
        values.update(TextureSimplify=0.,ColorSteps=6.,RimStrength=0.,RimPower=3.,RimColor=(.65,.8,1.))
    pins=list(node.get_editor_property('inputs'))
    existing={str(pin.get_editor_property('input_name')) for pin in pins}
    nodes={}
    for i,(key,val) in enumerate(values.items()):
        if key in existing:
            continue
        cls=ue.MaterialExpressionScalarParameter
        if isinstance(val,str):
            cls=ue.MaterialExpressionTextureObjectParameter
        elif isinstance(val,tuple):
            cls=ue.MaterialExpressionVectorParameter
            if key!='HairDirection':
                val=[((x+.055)/1.055)**2.4 for x in val]
            val=ue.LinearColor(*val,1.)
        n=M.create_material_expression(mat,cls,-1450,22500+250*i)
        n.set_editor_property('parameter_name',key)
        if isinstance(val,str):
            n.set_editor_property('texture',linear_texture(val))
            n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        else:
            n.set_editor_property('default_value',val)
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
        nodes[key]=n
    for key,index in [('HairOrigin',0),('HairAxisR',4),('HairAxisF',8),('HairOffsetWS',12)]:
        if key in existing:
            continue
        y=31700+index*75
        if key=='HairOffsetWS':
            n=M.create_material_expression(mat,ue.MaterialExpressionSubtract,-1450,y)
            for cls,channel,dy in [(ue.MaterialExpressionWorldPosition,'A',0),(ue.MaterialExpressionObjectPositionWS,'B',180)]:
                pos=M.create_material_expression(mat,cls,-1950,y+dy)
                assert M.connect_material_expressions(pos,'',n,channel)
        else:
            n=M.create_material_expression(mat,ue.MaterialExpressionVectorParameter,-1450,y)
            n.set_editor_property('parameter_name',key)
            n.set_editor_property('default_value',ue.LinearColor(0,0,0,0))
            n.set_editor_property('use_custom_primitive_data',True)
            n.set_editor_property('primitive_data_index',index)
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
        nodes[key]=n
    if nodes:
        node.set_editor_property('inputs',pins)
        for key,n in nodes.items():
            assert M.connect_material_expressions(n,'',node,key),key
    hair=(Path(__file__).resolve().parents[2]/'Shaders/Hair.ush').read_text(encoding='utf-8-sig')
    code=node.get_editor_property('code')
    if '// VRL Hair begin' in code:
        before,rest=code.split('// VRL Hair begin',1)
        code=before+hair+rest.split('// VRL Hair end',1)[1].lstrip()
    elif '// Socket centers' in code:
        code=code.replace('// Socket centers',hair+'shaded+=hairLight;\n// Socket centers',1)
    elif 'float3 shaded=' in code:
        code=code.replace('return shaded;',hair+'return shaded+hairLight;',1)
    else:
        before,sep,last=code.rpartition('return ')
        assert sep and 'Albedo' in last and 'lit' in last,last
        code=before+hair+'return hairLight + '+last
    if 'HairFollowSun' not in code:
        start=code.index(';',code.index('float3 L ='))+1
        code=code[:start]+'\nif(HairEnabled>.5 && HairFollowSun>.5) L=ResolvedView.AtmosphereLightDirection[0].xyz;'+code[start:]
    cap=(Path(__file__).resolve().parents[2]/'Shaders/MatCap.ush').read_text(encoding='utf-8-sig')
    if '// VRL MatCap begin' in code:
        before,rest=code.split('// VRL MatCap begin',1)
        code=before+cap+rest.split('// VRL MatCap end',1)[1].lstrip()
    elif '// Bake plane' in code:
        # Apply before the fringe projection, hair highlights and socket fill.
        code=code.replace('// Bake plane','float3 capBase=shaded;\n'+cap+'shaded=capBase;\n// Bake plane',1)
    else:
        before,sep,last=code.rpartition('return hairLight + ')
        assert sep and 'Albedo' in last,last
        code=before+'float3 capBase='+last.strip()+'\n'+cap+'return capBase+hairLight;\n'
    spec=(Path(__file__).resolve().parents[2]/'Shaders/Specular.ush').read_text(encoding='utf-8-sig')
    if '// VRL Specular begin' in code:
        before,rest=code.split('// VRL Specular begin',1)
        code=before+rest.split('// VRL Specular end',1)[1].lstrip()
    marker='// VRL MatCap end'
    assert code.count(marker)==1
    code=code.replace(marker,marker+'\n// VRL Specular begin\n'+spec+'// VRL Specular end')
    normals=(Path(__file__).resolve().parents[2]/'Shaders/HairNormals.ush').read_text(encoding='utf-8-sig')
    if '// VRL Shared normals end' in code:
        code=code.split('// VRL Shared normals end',1)[1].lstrip()
    if auto_toon:
        # Match Unity's display-space quantization before lighting, and rim before MatCap.
        if '// Toon surface begin' in code:
            code=code.split('// Toon surface begin',1)[0]+code.split('// Toon surface end',1)[1].lstrip()
        start=code.index('float3 capBase=')
        surface='''// Toon surface begin
if(TextureSimplify>0){
    float levels=max(2,round(ColorSteps))-1;
    float3 displayColor=pow(saturate(Albedo.rgb),1.0/2.2);
    Albedo.rgb=lerp(Albedo.rgb,pow(round(displayColor*levels)/levels,2.2),TextureSimplify);
}
// Toon surface end
'''
        code=code[:start]+surface+code[start:]
        if '// Unity rim' not in code:
            code=code.replace('// VRL MatCap begin','''// Unity rim
capBase+=RimColor.rgb*RimStrength*pow(1-saturate(dot(normalize(NormalWS),Parameters.CameraVector)),max(.001,RimPower));
// VRL MatCap begin''',1)
    node.set_editor_property('code',normals+code)


def extend_live(mat,custom):
    pins=list(custom.get_editor_property('inputs'))
    if any(str(pin.get_editor_property('input_name'))=='FringeLive' for pin in pins):
        return
    n=M.create_material_expression(mat,ue.MaterialExpressionTextureObjectParameter,-1450,20900)
    n.set_editor_property('parameter_name','FringeLive')
    n.set_editor_property('texture',ue.load_asset('/Game/VRL/T_VRLFaceSDF'))
    n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    pin=ue.CustomInput()
    pin.set_editor_property('input_name','FringeLive')
    custom.set_editor_property('inputs',pins+[pin])
    assert M.connect_material_expressions(n,'',custom,'FringeLive')


def extend_bangs(mat,custom):
    if 'FringeEnabled' in map(str,M.get_scalar_parameter_names(mat)):
        return
    pins=list(custom.get_editor_property('inputs'))
    nodes={}
    values=dict(FringeEnabled=0.,FringeDistance=.095,FringeDrop=.025,FringeStrength=.55,
                FringeSoftness=1.8,FringeProtection=1.,FringeTint=(.72,.53,.68),
                FringeMap=None,SunX=0.,SunY=0.,SunZ=0.)
    for i,(key,val) in enumerate(values.items()):
        cls=ue.MaterialExpressionScalarParameter
        if val is None:
            cls=ue.MaterialExpressionTextureObjectParameter
        elif isinstance(val,tuple):
            cls=ue.MaterialExpressionVectorParameter
            val=ue.LinearColor(*[((x+.055)/1.055)**2.4 for x in val],1.)
        n=M.create_material_expression(mat,cls,-1450,17800+i*260)
        n.set_editor_property('parameter_name',key)
        if val is None:
            n.set_editor_property('texture',ue.load_asset('/Game/VRL/T_VRLFaceSDF'))
            n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        else:
            n.set_editor_property('default_value',val)
        if key.startswith('Sun'):
            n.set_editor_property('use_custom_primitive_data',True)
            n.set_editor_property('primitive_data_index',dict(SunX=15,SunY=19,SunZ=23)[key])
        nodes[key]=n
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    custom.set_editor_property('inputs',pins)
    for key,node in nodes.items():
        assert M.connect_material_expressions(node,'',custom,key),key


def extend_angle(mat,custom):
    if 'SocketAngle' in map(str,M.get_scalar_parameter_names(mat)):
        return
    pins=list(custom.get_editor_property('inputs'))
    nodes={}
    # Negative defaults preserve each existing instance's original lid influence.
    for i,(key,value) in enumerate(dict(SocketAngle=0.,SocketMirror=0.,
            SocketRotationFollow=-1.,SocketHeightFollow=-1.).items()):
        node=M.create_material_expression(mat,ue.MaterialExpressionScalarParameter,-1450,16500+i*240)
        node.set_editor_property('parameter_name',key)
        node.set_editor_property('default_value',value)
        nodes[key]=node
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    custom.set_editor_property('inputs',pins)
    for key,node in nodes.items():
        assert M.connect_material_expressions(node,'',custom,key),key


def extend_eyes(mat,custom):
    if 'SocketFill' in map(str,M.get_scalar_parameter_names(mat)):
        return
    pins=list(custom.get_editor_property('inputs'))
    nodes={}
    # UV regions remain empty until the artist chooses the atlas or sets both regions.
    values=dict(SocketFill=0., SocketAU=0.,SocketAV=0.,SocketAW=0.,SocketAH=0.,
                SocketBU=0.,SocketBV=0.,SocketBW=0.,SocketBH=0.,SocketFlip=0.,
                SocketLineHeight=.47,SocketLineSoftness=.11,SocketShadowStrength=.83,
                SocketCastX=.13,SocketCastY=.29,SocketCastRadius=.27,SocketShadowSoftness=.059,
                SocketLidFollow=.14,SocketCastFollow=.65,SocketColor=(1.,1.,1.),
                SocketShadowColor=(.73297113,.5309433,.7584905))
    for i,(key,value) in enumerate(values.items()):
        vector=isinstance(value,tuple)
        n=M.create_material_expression(mat,ue.MaterialExpressionVectorParameter if vector else ue.MaterialExpressionScalarParameter,-1450,11100+i*240)
        n.set_editor_property('parameter_name',key)
        if vector:
            value=ue.LinearColor(*[((x+.055)/1.055)**2.4 for x in value],1.)
        n.set_editor_property('default_value',value)
        nodes[key]=n
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    custom.set_editor_property('inputs',pins)
    for key,node in nodes.items():
        assert M.connect_material_expressions(node,'',custom,key),key


def extend_face(mat,custom):
    if 'FaceWidth' in map(str,M.get_scalar_parameter_names(mat)):
        return
    pins=list(custom.get_editor_property('inputs'))
    nodes={}
    def new(cls):
        return M.create_material_expression(mat,cls,-1450,7800+len(nodes)*260)
    for name,index in [('FaceOrigin',12),('FaceAxisR',16),('FaceAxisF',20)]:
        n=new(ue.MaterialExpressionVectorParameter)
        n.set_editor_property('parameter_name',name)
        n.set_editor_property('default_value',ue.LinearColor(0,0,0,0))
        n.set_editor_property('use_custom_primitive_data',True)
        n.set_editor_property('primitive_data_index',index)
        nodes[name]=n
    for name,val in dict(FaceWidth=2.98,FaceHeight=3.375,FaceShiftX=0.,FaceShiftY=-.03,FaceDepth=.30,FaceSoftness=.035).items():
        n=new(ue.MaterialExpressionScalarParameter)
        n.set_editor_property('parameter_name',name)
        n.set_editor_property('default_value',val)
        nodes[name]=n
    n=new(ue.MaterialExpressionTextureObjectParameter)
    n.set_editor_property('parameter_name','ProjectedSDF')
    n.set_editor_property('texture',ue.load_asset('/Game/VRL/T_VRLFaceSDF'))
    n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    nodes['ProjectedSDF']=n
    for key in nodes:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    custom.set_editor_property('inputs',pins)
    for key,n in nodes.items():
        assert M.connect_material_expressions(n,'',custom,key),key


def extend_skin(mat, custom):
    if 'SkinMode' in map(str, M.get_scalar_parameter_names(mat)):
        return
    pins=list(custom.get_editor_property('inputs'))
    nodes={}
    def make(cls,x=-1550):
        return M.create_material_expression(mat,cls,x,5200+len(nodes)*270)
    for name,value in dict(SkinMode=0.,ShadowSteps=0.,NormalSmooth=0.,ShadowOverride=.82,
                            ArtLight=(1.,.95,.92),ArtShadow=(.32,.21,.385),DebugView=0.).items():
        vector=isinstance(value,tuple)
        node=make(ue.MaterialExpressionVectorParameter if vector else ue.MaterialExpressionScalarParameter)
        node.set_editor_property('parameter_name',name)
        node.set_editor_property('default_value',ue.LinearColor(*value,1) if vector else value)
        if name=='DebugView':
            node.set_editor_property('use_custom_primitive_data',True)
            node.set_editor_property('primitive_data_index',31)
        nodes[name]=node
    diff=make(ue.MaterialExpressionSubtract)
    pos=make(ue.MaterialExpressionWorldPosition,-2100)
    center=make(ue.MaterialExpressionObjectPositionWS,-2550)
    assert M.connect_material_expressions(pos,'',diff,'A')
    assert M.connect_material_expressions(center,'',diff,'B')
    nodes['OffsetWS']=diff
    for name in nodes:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    custom.set_editor_property('inputs',pins)
    for name,node in nodes.items():
        assert M.connect_material_expressions(node,'',custom,name),name


def build(convert=False, body=False):
    convert = convert or body
    master = folder + ("/M_VRLToon_Auto" if convert else "/M_VRLToon")
    instance = folder + ("/MI_VRLToon_Auto" if convert else "/MI_VRLToon")
    if body:
        master, instance = folder + "/M_VRLBodySkin", folder + "/MI_VRLBodySkin"
    if any(A.does_asset_exist(p) for p in (master, instance)):
        raise RuntimeError("Existing VRL assets preserved. Rename them before rebuilding.")
    code = (Path(__file__).resolve().parents[2] / "Shaders" / "Toon.ush").read_text(encoding="utf-8-sig")
    white = ue.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    if not white:
        raise RuntimeError("Default white texture unavailable.")
    mat = create(master, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    inputs = {}

    def add(name, cls):
        node = M.create_material_expression(mat, cls, -1150, len(inputs)*230-1200)
        inputs[name] = node
        return node

    def parameter(name, cls, value):
        node = add(name, cls)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", value)

    add("NormalWS", ue.MaterialExpressionPixelNormalWS)
    add("UV", ue.MaterialExpressionTextureCoordinate)
    for key, cls in (("Albedo", ue.MaterialExpressionTextureSampleParameter2D),
                     ("FaceMap", ue.MaterialExpressionTextureObjectParameter)):
        node = add(key, cls)
        node.set_editor_property("parameter_name", key)
        node.set_editor_property("texture", white)
    for key, rgb in dict(LightWS=(1,0.5,0.6), HeadForward=(1,0,0),
                         HeadRight=(0,1,0), ShadowTint=(0.55,0.34,0.49)).items():
        parameter(key, ue.MaterialExpressionVectorParameter, ue.LinearColor(*rgb, 1))
    for key, value in dict(Threshold=0.1, Softness=0.055, FaceOffset=0.0,
                           VerticalInfluence=0.35, FaceWeight=0.0).items():
        parameter(key, ue.MaterialExpressionScalarParameter, value)
    if convert:
        parameter("BaseTint", ue.MaterialExpressionVectorParameter, ue.LinearColor(1,1,1,1))
        code = code.replace("return Albedo *", "return BaseTint.rgb * Albedo *")
    if body:
        add("ViewWS", ue.MaterialExpressionCameraVectorWS)
        for key in ("SkinMask", "ThinMap"):
            node = add(key, ue.MaterialExpressionTextureSampleParameter2D)
            node.set_editor_property("parameter_name", key)
            node.set_editor_property("texture", white)
        for key, value in dict(Threshold=.46, Softness=.081).items():
            inputs[key].set_editor_property("default_value", value)
        for key, value in dict(SkinAmount=1., RampStrength=1., RampStart=.44, RampPivot=.55,
                               SkinWidth=.6, Scatter=.25, Transmission=1.3, LineWidth=7.9,
                               LineFeather=.69, LineOpacity=.56, Fill=.12, KeyStrength=1.).items():
            parameter(key, ue.MaterialExpressionScalarParameter, value)
        for key, rgb in dict(Warmth=(1,.6186592,0),LineColor=(1,.7621176,.7150943)).items():
            linear = [((x+.055)/1.055)**2.4 if x>.04045 else x/12.92 for x in rgb]
            parameter(key, ue.MaterialExpressionVectorParameter, ue.LinearColor(*linear,1))
        code = code.split("return BaseTint.rgb")[0] + (Path(__file__).resolve().parents[2] / "Shaders" / "BodySkin.ush").read_text(encoding="utf-8-sig")
    custom = M.create_material_expression(mat, ue.MaterialExpressionCustom, -470, 0)
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    custom.set_editor_property("inputs", pins)
    custom.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("code", code)
    for name, node in inputs.items():
        if not M.connect_material_expressions(node, "", custom, name):
            raise RuntimeError("Cannot wire " + name)
    if not M.connect_material_property(custom, "", ue.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Cannot wire Emissive Color")
    if convert:
        if body:
            extend_skin(mat,custom)
            extend_face(mat,custom)
            extend_eyes(mat,custom)
            extend_angle(mat,custom)
            extend_bangs(mat,custom)
            extend_live(mat,custom)
        opacity = M.create_material_expression(mat, ue.MaterialExpressionMultiply, -300, 500)
        for key, pin in (("Albedo","A"), ("BaseTint","B")):
            if not M.connect_material_expressions(inputs[key], "A", opacity, pin):
                raise RuntimeError("Cannot wire alpha: " + key)
        for prop in (ue.MaterialProperty.MP_OPACITY, ue.MaterialProperty.MP_OPACITY_MASK):
            if not M.connect_material_property(opacity, "", prop):
                raise RuntimeError("Cannot wire opacity")
    extend_surface(mat,custom)
    M.recompile_material(mat)
    mi = create(instance, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    M.set_material_instance_parent(mi, mat)
    M.update_material_instance(mi)
    for obj in (mat, mi):
        if not A.save_loaded_asset(obj, False):
            raise RuntimeError("Save failed for " + obj.get_name())
    ue.log("VRL Toon created under /Game/VRL")


if __name__ == "__main__":
    if not A.does_asset_exist(master):
        build()
    if not A.does_asset_exist(master + "_Auto"):
        build(convert=True)
    if not A.does_asset_exist(folder + "/M_VRLBodySkin"):
        build(body=True)







