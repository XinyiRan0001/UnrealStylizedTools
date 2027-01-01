"""Run from Tools > Execute Python Script in Unreal Editor."""
from pathlib import Path
import unreal as ue

M = ue.MaterialEditingLibrary
A = ue.EditorAssetLibrary
folder = "/VRLStylized/Core"
master = folder + "/M_VRLToon"
instance = folder + "/MI_VRLToon"


def create(path, cls, factory):
    directory, name = path.rsplit("/", 1)
    asset = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, directory, cls, factory)
    if not asset:
        raise RuntimeError("Could not create " + path)
    return asset


RIG_KEYS=('RigDirection','RigKey','RigFill','RigRim','RigFillAxis','RigRimAxis')

def lighting_collection(name='MPC_VRLLighting', keys=RIG_KEYS):
    path=folder+'/'+name
    if A.does_asset_exist(path):
        asset=ue.load_asset(path)
    else:
        asset=create(path,ue.MaterialParameterCollection,ue.MaterialParameterCollectionFactoryNew())
    params=list(asset.get_editor_property('vector_parameters'))
    names={str(x.get_editor_property('parameter_name')) for x in params}
    for key in keys:
        if key in names:continue
        value=ue.CollectionVectorParameter()
        value.set_editor_property('parameter_name',key)
        value.set_editor_property('default_value',ue.LinearColor(0,16 if key=="VRLDebugSettings" else 0,0,0))
        params.append(value)
    if len(params)>len(names):
        asset.set_editor_property('vector_parameters',params)
        assert A.save_loaded_asset(asset,False)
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


def ensure_surface_mask(mat,node):
    # Opaque and back-culled materials stay on the normal raster path. Front culling
    # uses a masked two-sided instance and rejects front faces in the mask.
    if 'VRLFrontCull' in map(str,M.get_scalar_parameter_names(mat)):
        return
    alpha=M.get_material_property_input_node(mat,ue.MaterialProperty.MP_OPACITY_MASK)
    if not alpha:
        alpha=M.create_material_expression(mat,ue.MaterialExpressionMultiply,-300,500)
        inputs={str(n.get_editor_property('parameter_name')):n for n in M.get_inputs_for_material_expression(mat,node)
                if isinstance(n,(ue.MaterialExpressionTextureSampleParameter2D,ue.MaterialExpressionVectorParameter))}
        for key,pin in (('Albedo','A'),('BaseTint','B')):
            assert M.connect_material_expressions(inputs[key],'A',alpha,pin)
        assert M.connect_material_property(alpha,'',ue.MaterialProperty.MP_OPACITY)
    sign=M.create_material_expression(mat,ue.MaterialExpressionTwoSidedSign,-300,700)
    mode=M.create_material_expression(mat,ue.MaterialExpressionScalarParameter,-300,850)
    mode.set_editor_property('parameter_name','VRLFrontCull')
    mask=M.create_material_expression(mat,ue.MaterialExpressionCustom,50,500)
    links={'SourceAlpha':alpha,'SideSign':sign,'FrontMode':mode}
    pins=[]
    for name in links:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    mask.set_editor_property('inputs',pins)
    mask.set_editor_property('output_type',ue.CustomMaterialOutputType.CMOT_FLOAT1)
    mask.set_editor_property('code','return FrontMode<.5?SourceAlpha:(SideSign>0?-1.0:(FrontMode<1.5?1.0:SourceAlpha));')
    for name,source in links.items():
        assert M.connect_material_expressions(source,'',mask,name)
    assert M.connect_material_property(mask,'',ue.MaterialProperty.MP_OPACITY_MASK)

def body_controls(code, tracked):
    # Recreate tagged blocks when upgrading an existing graph.
    import re
    code=re.sub(r'// Skin controls begin.*?// Skin controls end\n','',code,flags=re.S)
    def insert(marker,block):
        nonlocal code
        assert code.count(marker)==1, marker
        code=code.replace(marker,'// Skin controls begin\n'+block+'\n// Skin controls end\n'+marker)
    if tracked:
        insert('float softBand =',"""bool vrlMatch=BodyShading<.5 ? (FaceClean>.5 && SocketAW>0 && SocketBW>0) : BodyShading<1.5;
float vrlWidth=max(BodySoftness,.75*slope);
lightBand=vrlMatch?smoothstep(-vrlWidth,vrlWidth,dist):smoothstep(-Softness,Softness,ndl-Threshold);""")
        code=code.replace('max(faceMix,saturate(SkinMask.r*SkinAmount))','1.0')
        code=code.replace('+Warmth.rgb*(scatterAmount*wrap+trans)*(1-saturate(-paintValue))','')
        code=code.replace('+baseRGB*Warmth.rgb*(scatterAmount*wrap+trans)*(1-saturate(-paintValue))','')
        code=code.replace('float vrlClean=faceMix*step(.5,FaceClean);','float vrlClean=vrlMatch?1-faceMix*(1-step(.5,FaceClean)):faceMix*step(.5,FaceClean);')
        insert('float customFace=', 'if(vrlMatch && coolStyle) palette=lerp(CoolColor.rgb,WarmColor.rgb,lightBand);')
        insert('// VRL Rig end',"""capBase+=rigRGB*baseRGB*Warmth.rgb*KeyStrength*SkinMask.r*float(SkinAmount>.5)*(scatterAmount*wrap+trans)*(1-saturate(-paintValue));""")
    else:
        insert('float lit = lerp(body,face,saturate(FaceWeight));',"""bool vrlMatch=BodyShading>=.5 && BodyShading<1.5;
float vrlNdl=dot(toonN,L);
float vrlDist=(vrlNdl-Threshold)*.5;
float vrlWidth=max(BodySoftness,.75*length(float2(ddx(vrlDist),ddy(vrlDist))));
if(vrlMatch) body=smoothstep(-vrlWidth,vrlWidth,vrlDist);""")
        insert('capBase*=rigRGB*toonPalette', 'if(vrlMatch && coolStyle) toonPalette=lerp(CoolColor.rgb,WarmColor.rgb,lit);')
        insert('// VRL Rig end',"""if(vrlMatch){
    capBase=vrlBase*(rigRGB*toonPalette*lerp(DarkGrade.rgb,LightGrade.rgb,lit)+ambientTint*cleanSky*AmbientStrength);
    hairLight=0;
    debugSpec=0;
    debugRim=0;
}
float vrlWrap=1-smoothstep(0,max(.001,SkinWidth),abs(vrlDist)*2);
float vrlEdge=1-saturate(dot(toonN,Parameters.CameraVector));
float vrlBack=ThinMap.r*Transmission*saturate(-vrlNdl)*vrlEdge*vrlEdge;
capBase+=rigRGB*vrlBase*Warmth.rgb*SkinMask.r*float(SkinAmount>.5)*(Scatter*vrlWrap+vrlBack)*(1-saturate(-paintValue));""")
    return code

CAST_KEYS=('CastOrigin','CastRight','CastUp','CastForward')

EXTRA_KEYS=('ExtraSettings',)+tuple('Extra'+kind+str(i) for i in range(4) for kind in ('Pos','Dir','Power'))

def strip_extra(code):
    import re
    return re.sub(r'// Extra start\n.*?// Extra end\n','',code,flags=re.S)

def extend_extra(mat,node):
    code=strip_extra(node.get_editor_property('code'))
    marker='float rimView='
    assert code.count(marker)==1 and 'CastPosition' in code
    shader=(Path(__file__).resolve().parents[2]/'Shaders/AdditionalLights.ush').read_text()
    collection=lighting_collection(keys=RIG_KEYS+CAST_KEYS+EXTRA_KEYS)
    pins=list(node.get_editor_property('inputs'))
    existing={str(pin.get_editor_property('input_name')) for pin in pins}
    nodes={}
    for i,key in enumerate(EXTRA_KEYS):
        if key in existing:continue
        n=M.create_material_expression(mat,ue.MaterialExpressionCollectionParameter,-2700,18500+i*260)
        n.set_editor_property('collection',collection)
        n.set_editor_property('parameter_name',key)
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
        nodes[key]=n
    if nodes:
        node.set_editor_property('code','return float3(0,0,0);')
        node.set_editor_property('inputs',pins)
        for key,n in nodes.items():
            assert M.connect_material_expressions(n,'',node,key),key
    node.set_editor_property('code',code.replace(marker,shader+marker))

def strip_cast(code):
    import re
    return re.sub(r'// Cast start\n.*?// Cast end\n','',code,flags=re.S)

def extend_cast(mat,node):
    path=folder+'/RT_VRLCastDepth'
    if A.does_asset_exist(path):
        depth=ue.load_asset(path)
    else:
        depth=create(path,ue.TextureRenderTarget2D,ue.TextureRenderTargetFactoryNew())
        depth.set_editor_property('render_target_format',ue.TextureRenderTargetFormat.RTF_R32F)
        depth.set_editor_property('size_x',1024)
        depth.set_editor_property('size_y',1024)
        assert A.save_loaded_asset(depth,False)
    collection=lighting_collection(keys=RIG_KEYS+CAST_KEYS)
    pins=list(node.get_editor_property('inputs'))
    existing={str(pin.get_editor_property('input_name')) for pin in pins}
    nodes={}
    for i,key in enumerate(CAST_KEYS+('CastPosition','CastDepth')):
        if key in existing:continue
        if key in CAST_KEYS:
            n=M.create_material_expression(mat,ue.MaterialExpressionCollectionParameter,-2700,16500+i*260)
            n.set_editor_property('collection',collection)
            n.set_editor_property('parameter_name',key)
        elif key=='CastPosition':
            n=M.create_material_expression(mat,ue.MaterialExpressionWorldPosition,-2700,17800)
        else:
            n=M.create_material_expression(mat,ue.MaterialExpressionTextureObject,-2700,18100)
            n.set_editor_property('texture',depth)
            n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
        nodes[key]=n
    if nodes:
        node.set_editor_property('inputs',pins)
        for key,n in nodes.items():
            assert M.connect_material_expressions(n,'',node,key),key
    code=strip_cast(node.get_editor_property('code'))
    def before(marker,block):
        nonlocal code
        assert code.count(marker)==1,(mat.get_name(),marker,code.count(marker))
        code=code.replace(marker,'// Cast start\n'+block+'\n// Cast end\n'+marker)
    shader=(Path(__file__).resolve().parents[2]/'Shaders/CastShadow.ush').read_text()
    before('float3 L = LightWS',shader)
    if mat.get_name()=='M_VRLBodySkin':
        before('dist=lerp(dist,signedFace',"""float castProtect=vrlMatch?1-faceMix*(1-step(.5,FaceClean)):faceMix*step(.5,FaceClean);
float castBand=lerp(castDiffuse,1,castProtect);
lightBand*=castBand;
body*=castBand;
if(castBand<1) dist=min(dist,castBand-.5);""")
        before('float scatterAmount=Scatter;', 'if(coolStyle) palette*=lerp(castBand,1.,faceMix);')
        before('float3 skinRGB=', 'scatterAmount*=lerp(castVisibility,1,castProtect);')
    else:
        before('// VRL Hair begin','if(!vrlMatch) lit*=castDiffuse;')
        before('float3 mapRGB=', 'if(!vrlMatch) rampCoord*=castDiffuse;')
        before('    float slopeRamp=', 'if(!vrlMatch && castDiffuse<1) fieldRamp=min(fieldRamp,castDiffuse-.5);')
    for marker,expr in [('debugRim=RimColor','rimWeight*=castVisibility;'),
                        ('capBase+=rigRGB*SpecTint','specVisibility*=castVisibility;'),
                        ('capBase+=rigRGB*fiberCloth','lightCloth*=castVisibility;'),
                        ('hairLight=rigRGB*highlights','visibility*=castVisibility;')]:
        before(marker,expr)
    node.set_editor_property('code',code)

def extend_mouth(mat,node):
    if mat.get_name()!='M_VRLBodySkin':
        return
    pins=list(node.get_editor_property('inputs'))
    names={str(pin.get_editor_property('input_name')) for pin in pins}
    new={}
    for index,key in enumerate(('MouthAnchor','MouthSpan','MouthUpper','MouthLower','MouthVolume','MouthSpread'),24):
        if key in names: continue
        n=M.create_material_expression(mat,ue.MaterialExpressionScalarParameter,-2800,22800+index*180)
        n.set_editor_property('parameter_name',key)
        n.set_editor_property('default_value',0.)
        n.set_editor_property('use_custom_primitive_data',True)
        n.set_editor_property('primitive_data_index',index)
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
        new[key]=n
    if new:
        node.set_editor_property('inputs',pins)
        for key,n in new.items():
            assert M.connect_material_expressions(n,'',node,key),key
    source=(Path(__file__).resolve().parents[2]/'Shaders/BodySkin.ush').read_text(encoding='utf-8-sig')
    code=node.get_editor_property('code')
    begin='// Dynamic facial SDF begin'
    end='float mapValue=Texture2DSampleLevel(ProjectedSDF'
    if end in code:
        code=code[:code.index(begin if begin in code else end)]+source[source.index(begin):source.index(end)]+code[code.index(end):]
        node.set_editor_property('code',code)


def extend_surface(mat,node):
    extend_mouth(mat,node)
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
    values.update(ClothEnabled=0.,ClothTint=(1.,.95,.9),ClothSheen=.35,ClothGloss=.1,
                  ClothRoughness=.75,ClothStretch=.1,ClothAngle=0.,ClothMask='T_HairWhite')
    values.update(StylizedSpecular=0.,SpecTint=(1.,1.,1.),SpecIntensity=.45,
                  SpecSize=.22,SpecFeather=.25,SpecMask='T_HairWhite',SpecFollowSun=0.)
    values.update(HairNormalSmooth=0.,HairCenterHeight=.22,HairCenterDepth=-.50,
                  HairHeightRatio=1.12,HairDepthRatio=1.)
    values.update(ContactReceive=1.,BrowRole=0.,BrowSource=0.,BrowMask='T_HairWhite',FeatureMask='T_HairWhite',
                  FeatureMaskSet=0.,BrowOpacity=.65,BrowDistance=.08,BrowFade=.5,BrowTint=(1.,1.,1.))
    values.update({f'Brow{i}{k}':0. for i in range(2) for k in range(4)})
    body_skin=mat.get_name()=='M_VRLBodySkin'
    # Body Skin already has its own fill, palette and skin highlight.
    values.update(BaseTint=(1.,1.,1.),DarkGrade=(1.,1.,1.),LightGrade=(1.,1.,1.),
                  CoolColor=(.18,.32,.65),WarmColor=(1.,.75,.38),MaterialStyle=0.,ColorSaturation=1.,
                  CelStrength=1. if body_skin else .8,AmbientStrength=.5,
                  SpecularStrength=0. if body_skin else .2,SpecularPower=48.,
                  TextureSimplify=0.,ColorSteps=6.,RimStrength=0.,RimPower=3.,RimColor=(.65,.8,1.))
    values.update(GlowEnabled=0.,GlowColor=(1.,1.,1.),GlowPower=2.,GlowMap='T_HairWhite',GlowContribution=1.)
    # Preserve the existing Body Skin palette until the user assigns a texture.
    if mat.get_name()!='M_VRLBodySkin':
        values.update(LineWidth=0.,LineColor=(.94,.57,.49),LineOpacity=.65,LineFeather=.35)
    values.update(RampMap='WhiteSquareTexture',RampAssigned=0.,RampStrength=0.,RampPivot=.52)
    values.update(ArtPreview=0.,PaintEnabled=0.,PaintMode=0.,PaintStrength=1.,PaintInvert=0.,PaintMap='T_HairWhite',
                  EditNormals=0.,EditShape=0.,EditAxis=(0.,0.,1.),EditCenter=(0.,0.,0.),EditRadii=(100.,100.,100.),EditWeight=.5,EditMask='T_HairWhite')
    if mat.get_name()=='M_VRLBodySkin':
        values.update(FringeBlend=0.,FaceEnabled=1.,FaceClean=1.,FaceMatchShadow=1.,FaceRampPoint=.44,FaceTint=(.82,.65,.63))
    values.update(BodyShading=0.,BodySoftness=.09,SkinAmount=0.,Scatter=.18,SkinWidth=.45,Transmission=.4,
                  SkinMask='T_HairWhite',ThinMap='T_HairWhite',Warmth=(1.,.38,.25))
    pins=list(node.get_editor_property('inputs'))
    existing={str(pin.get_editor_property('input_name')) for pin in pins}
    nodes={}
    collection=lighting_collection()
    debug=lighting_collection('MPC_VRLDebug',('VRLDebugSettings',))
    for i,key in enumerate(RIG_KEYS+('VRLDebugSettings',)):
        if key in existing:continue
        n=M.create_material_expression(mat,ue.MaterialExpressionCollectionParameter,-2300,14000+i*260)
        n.set_editor_property('collection',debug if key=='VRLDebugSettings' else collection)
        n.set_editor_property('parameter_name',key)
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
        nodes[key]=n
    for i,(key,val) in enumerate(values.items()):
        if key in existing:
            continue
        cls=ue.MaterialExpressionScalarParameter
        if isinstance(val,str):
            cls=ue.MaterialExpressionTextureSampleParameter2D if key in ('PaintMap','EditMask','SkinMask','ThinMap') else ue.MaterialExpressionTextureObjectParameter
        elif isinstance(val,tuple):
            cls=ue.MaterialExpressionVectorParameter
            if key not in ('HairDirection','EditAxis','EditCenter','EditRadii'):
                val=[((x+.055)/1.055)**2.4 for x in val]
            val=ue.LinearColor(*val,1.)
        n=M.create_material_expression(mat,cls,-1450,22500+250*i)
        n.set_editor_property('parameter_name',key)
        if isinstance(val,str):
            n.set_editor_property('texture',ue.load_asset('/Engine/EngineResources/WhiteSquareTexture') if key=='RampMap' else linear_texture(val))
            if key in ('PaintMap','EditMask','SkinMask','ThinMap'):
                n.set_editor_property('sampler_source',ue.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
            n.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_COLOR if key=='RampMap' else ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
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
    code=strip_extra(strip_cast(node.get_editor_property('code')))
    if mat.get_name()=='M_VRLBodySkin' and '// Composite fringe' not in code:
        # Upgrade already generated graphs without replacing their other shading blocks.
        source=(Path(__file__).resolve().parents[2]/'Shaders/BodySkin.ush').read_text(encoding='utf-8-sig')
        mask=source[source.index('// Bake plane'):source.index('dist=lerp(dist,signedFace')]
        composite=source[source.index('// Composite fringe'):source.index('// Socket centers')]
        start=code.index('// Bake plane')
        end=code.index('shaded*=lerp(float3(1,1,1),FringeTint.rgb,fringeAmount);',start)
        code=code[:start]+composite+code[code.index(';',end)+1:]
        assert 'lightBand=lerp(lightBand,sdfBand,faceMix);' in code
        code=code.replace('lightBand=lerp(lightBand,sdfBand,faceMix);',mask,1)
        code=code.replace('float opacity=LineOpacity','float opacity=LineOpacity*(1-unified*fringeWeight)',1)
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
    elif '// Composite fringe' in code:
        # Apply before the fringe projection, hair highlights and socket fill.
        code=code.replace('// Composite fringe','float3 capBase=shaded;\n'+cap+'shaded=capBase;\n// Composite fringe',1)
    else:
        before,sep,last=code.rpartition('return hairLight + ')
        assert sep and 'Albedo' in last,last
        code=before+'float3 capBase='+last.strip()+'\n'+cap+'return capBase+hairLight;\n'
    spec=(Path(__file__).resolve().parents[2]/'Shaders/Specular.ush').read_text(encoding='utf-8-sig')
    coverage='float clothCoverage=0;\n[branch] if(ClothEnabled>.5 && HairEnabled<.5) clothCoverage=saturate(Texture2DSample(ClothMask,View.MaterialTextureBilinearWrapedSampler,UV).r);\n'
    cloth=(Path(__file__).resolve().parents[2]/'Shaders/Cloth.ush').read_text(encoding='utf-8-sig')
    spec+='\n'+cloth.replace('/*Tint*/Albedo.rgb','vrlBase')
    spec='float3 beforeSpec=capBase;\n'+spec+'\ndebugSpec=capBase-beforeSpec;\n'
    if '// VRL Specular begin' in code:
        before,rest=code.split('// VRL Specular begin',1)
        code=before+rest.split('// VRL Specular end',1)[1].lstrip()
    marker='// VRL MatCap end'
    assert code.count(marker)==1
    code=code.replace(marker,marker+'\n// VRL Specular begin\n'+spec+'// VRL Specular end')
    normals=(Path(__file__).resolve().parents[2]/'Shaders/HairNormals.ush').read_text(encoding='utf-8-sig')
    if '// VRL Shared normals end' in code:
        code=code.split('// VRL Shared normals end',1)[1].lstrip()
    if '// Toon surface begin' in code:
        code=code.split('// Toon surface begin',1)[0]+code.split('// Toon surface end',1)[1].lstrip()
    if '// Unity rim' in code:
        code=code.split('// Unity rim',1)[0]+code[code.index('// VRL MatCap begin'):]
    if mat.get_name() in ('M_VRLToon_Auto','M_VRLToon'):
        start=code.index('float3 capBase=')
        end=code.find('// Base lighting end',start)
        end=end+len('// Base lighting end') if end>=0 else code.index(';',start)+1
        lighting=(Path(__file__).resolve().parents[2]/'Shaders/BaseLighting.ush').read_text().strip()
        lighting=lighting.replace('// Cloth coverage',coverage)
        code=code[:start]+lighting+code[end:]
    normal_pass=(Path(__file__).resolve().parents[2]/'Shaders/OutlineCapture.ush').read_text()
    if mat.get_name()=='M_VRLBodySkin':
        socket=code.split('// Socket centers',1)[1]
        socket=socket[socket.index('float2 eyeUV='):socket.index('float2 eyeP=')]
        frame=code[code.index('float span=length(FaceAxisR'):code.index('float lr=dot(L,rightDir)')]
        assert 'float faceMix=' in frame
        normal_pass=normal_pass.replace('// Socket exclusion',socket+frame+'isSocket=SocketFill>0 && maskEye>0; protection=faceMix;')
    feature=(Path(__file__).resolve().parents[2]/'Shaders/BrowFeature.ush').read_text()
    if mat.get_name()=='M_VRLBodySkin':
        feature=feature.replace('// Head frame','if(dot(FaceAxisF.rgb,FaceAxisF.rgb)>.5) facing=normalize(FaceAxisF.rgb);')
    feature=feature.replace('/*Tint*/','BaseTint.rgb * ')
    # Controller overrides manual direction only while a scene key is bound.
    if 'bool rigActive=' not in code:
        start=code.index('float3 L =')
        code=code[:start]+'''bool rigActive=RigDirection.w>.5;
float3 rigRGB=rigActive?RigKey.rgb:float3(1,1,1);
'''+code[start:]
        line='if(HairEnabled>.5 && HairFollowSun>.5)'
        assert line in code
        code=code.replace(line,'if(rigActive) L=RigDirection.xyz; else '+line)
        code=code.replace('if(dot(trackedSun,trackedSun)>.5)', 'if(!rigActive && dot(trackedSun,trackedSun)>.5)')
        code=code.replace('KeyStrength*(', 'rigRGB*KeyStrength*(')
        code=code.replace('float3 shaded=lerp(baseRGB*','float3 shaded=lerp(rigRGB*baseRGB*')
    code=code.replace('SpecFollowSun>.5 ?', 'SpecFollowSun>.5 && !rigActive ?')
    code=code.replace('dot(sunCloth,sunCloth)>.5 ?', 'dot(sunCloth,sunCloth)>.5 && !rigActive ?')
    code=code.replace('capBase+=SpecTint.rgb','capBase+=rigRGB*SpecTint.rgb').replace('capBase+=fiberCloth','capBase+=rigRGB*fiberCloth')
    code=code.replace('hairLight=highlights*visibility;', 'hairLight=rigRGB*highlights*visibility;')
    if '// VRL Rig begin' in code:
        before,rest=code.split('// VRL Rig begin',1)
        code=before+rest.split('// VRL Rig end',1)[1].lstrip()
    marker='// VRL Specular end'
    rig=(Path(__file__).resolve().parents[2]/'Shaders/Lighting.ush').read_text()
    rig=rig.replace('/*Tint*/Albedo.rgb','vrlBase')
    code=code.replace(marker,marker+'\n// VRL Rig begin\n'+rig+'// VRL Rig end\n',1)
    emission=(Path(__file__).resolve().parents[2]/'Shaders/Emission.ush').read_text()
    # Strip the previous addition on rebuild, leaving diagnostic outputs unchanged.
    code=code.replace('return vrlGlow + ','return ')
    code=code.replace('return shaded;', 'return vrlGlow + shaded;')
    before,sep,last=code.rpartition('return ')
    assert sep and ';' in last
    code=before+'return vrlGlow + '+last
    art=(Path(__file__).resolve().parents[2]/'Shaders/ArtControls.ush').read_text()
    normals=normals.replace('// VRL Shared normals end',art+'\n// VRL Shared normals end')
    if '// Painted diffuse' not in code:
        band='float lit = lerp(body,face,saturate(FaceWeight));'
        assert band in code
        code=code.replace(band,band+'\n// Painted diffuse\nlit=lerp(lit,paintTarget,paintAmount);',1)
    if mat.get_name()=='M_VRLBodySkin' and 'sdfBand=lerp(sdfBand,paintTarget,paintAmount);' not in code:
            band='// Bake plane'
            assert band in code
            code=code.replace(band,'''body=lerp(body,paintTarget,paintAmount);
sdfBand=lerp(sdfBand,paintTarget,paintAmount);
lightBand=lerp(lightBand,paintTarget,paintAmount);
'''+band,1)
            code=code.replace('float opacity=LineOpacity', 'float opacity=LineOpacity*(1-paintAmount)')
            code=code.replace('(scatterAmount*wrap+trans)', '(scatterAmount*wrap+trans)*(1-saturate(-paintValue))')
            code=code.replace('min(.95,NormalSmooth)*','(1-normalAmount)*min(.95,NormalSmooth)*')
    if mat.get_name()=='M_VRLBodySkin' and '// Custom body ramp' not in code:
        marker='float3 palette=lerp(lerp(ShadowTint.rgb,1,lightBand),ramp,RampStrength);'
        assert marker in code
        code=code.replace(marker,'''// Custom body ramp. The face and body use the same painted band and pivot.
if(RampAssigned>.5) ramp=Texture2DSampleLevel(RampMap,RampMapSampler,float2(saturate(u),.5),0).rgb;
'''+marker)
    debug_pass=(Path(__file__).resolve().parents[2]/'Shaders/RenderingDebug.ush').read_text()
    debug_pass=debug_pass.replace('/*Tint*/','BaseTint.rgb * ')
    if '// VRL view outputs' not in code:
        outputs='''// VRL view outputs
if(vrlView==5) return debugSpec+hairLight;
if(vrlView==6) return debugRim;
'''
        if mat.get_name()=='M_VRLBodySkin':
            code=code.replace('int dbg=(int)round(DebugView)-9300;', 'int dbg=vrlView==0?(int)round(DebugView)-9300:0;')
            marker='sdfBand=lerp(sdfBand,paintTarget,paintAmount);'
            assert marker in code
            code=code.replace(marker,'if(vrlView==4) return (faceRegion*sdfBand).xxx;\n'+marker)
            marker='shaded+=hairLight;'
            outputs+='''if(vrlView==3) return lightBand.xxx;
float debugFringe=saturate(fringeMask*FringeStrength);
if(vrlView==9) return debugFringe.xxx;
if(vrlView==11) return float3((1-sdfBand)*faceMix,debugFringe,0);
'''
        else:
            marker='return vrlGlow + capBase+hairLight;'
            outputs+='''if(vrlView==3) return lit.xxx;
if(vrlView==4) return (face*saturate(FaceWeight)).xxx;
if(vrlView==9) return float3(0,0,0);
if(vrlView==11) return float3((1-lerp(face,paintTarget,paintAmount))*saturate(FaceWeight),0,0);
'''
        assert marker in code
        code=code.replace(marker,outputs+marker)
    # Regenerate this stage at every upgrade. Earlier masters keep their authored overrides.
    shaders=Path(__file__).resolve().parents[2]/'Shaders'
    surface=(shaders/'SurfaceColor.ush').read_text()
    rim=(shaders/'MaterialRim.ush').read_text()
    if body_skin:
        code=code.replace('float3 baseRGB = BaseTint.rgb * Albedo.rgb;', 'float3 baseRGB = vrlBase;')
        if '// Body base style' not in code:
            marker='float3 palette=lerp(lerp(ShadowTint.rgb,1,lightBand),ramp,RampStrength);'
            assert marker in code
            code=code.replace(marker,'''// Body base style
float3 shadowSide=ShadowTint.rgb*CelStrength;
float3 palette=lerp(lerp(shadowSide,1,lightBand),ramp,RampStrength);
float3 outsideSkin=lerp(shadowSide,1,body);
if(coolStyle){
    float halfWrap=lerp(saturate(ndl*.5+.5),paintTarget,paintAmount);
    float3 faceColors=lerp(CoolColor.rgb,WarmColor.rgb,faceBand);
    float3 skinColors=lerp(CoolColor.rgb,WarmColor.rgb,lightBand)*halfWrap;
    palette=lerp(skinColors,faceColors,faceMix);
    outsideSkin=lerp(CoolColor.rgb,WarmColor.rgb,body)*halfWrap;
}''')
            code=code.replace('if (SkinMode>.5) {','if (!coolStyle && SkinMode>.5) {')
            code=code.replace('rigRGB*baseRGB*lerp(ShadowTint.rgb,1,body)','rigRGB*baseRGB*outsideSkin')
            code=code.replace('saturate(ShadowTint.rgb),sdfDark','saturate(coolStyle?CoolColor.rgb/max(WarmColor.rgb,.0001):shadowSide),sdfDark')
    cap_marker='// VRL MatCap begin'
    body_lighting=coverage+'''capBase+=vrlBase*ambientTint*sky*AmbientStrength;
if(HairEnabled<.5 && StylizedSpecular<.5 && SpecularStrength>0){
    float3 halfDir=L+Parameters.CameraVector;
    float highlight=pow(saturate(dot(toonN,halfDir/max(length(halfDir),1.e-6))),SpecularPower);
    capBase+=rigRGB*smoothstep(.45,.55,highlight)*lightBand*SpecularStrength*(1-clothCoverage)*(1-faceMix);
}
''' if body_skin else ''
    clean='faceMix' if body_skin else 'saturate(FaceWeight)'
    band='lightBand' if body_skin else 'lit'
    code=code.replace(cap_marker,cap_marker+'\n'+body_lighting+'float vrlClean='+clean+';\n'+rim,1)
    code=code.replace('// VRL MatCap end','capBase*=lerp(DarkGrade.rgb,LightGrade.rgb,'+band+');\n// VRL MatCap end',1)
    assert code.count('float vrlClean=')==1 and code.count('float clothCoverage=')==1
    normals=normals.replace('// VRL Shared normals end',surface+'\n// VRL Shared normals end')
    if body_skin:
        # Keep face and body controls independent. Rebuilt blocks and persisted blocks
        # must both survive repeated material upgrades.
        code=code.replace('float faceMix=faceRegion*saturate(FaceWeight);','float faceMix=faceRegion*saturate(FaceWeight)*step(.5,FaceEnabled);')
        code=code.replace('float u = RampPivot + t*(t<0 ? max(0,RampPivot-RampStart) : 1-RampPivot);',
                          'float u = RampPivot + t*(t<0 ? max(0,RampPivot-lerp(RampStart,FaceRampPoint,faceMix)) : 1-RampPivot);')
        if 'float customFace=' not in code:
            code=code.replace('float scatterAmount=Scatter;', '''float customFace=faceMix*(1-step(.5,FaceMatchShadow));
float3 customPalette=lerp(FaceTint.rgb,coolStyle?WarmColor.rgb:float3(1,1,1),faceBand);
palette=lerp(palette,customPalette,customFace);
float scatterAmount=Scatter;''',1)
            code=code.replace('ArtShadow.rgb,ShadowOverride);','ArtShadow.rgb,ShadowOverride*(1-customFace));')
            code=code.replace('saturate(coolStyle?CoolColor.rgb/max(WarmColor.rgb,.0001):shadowSide),sdfDark',
                              'saturate(lerp(coolStyle?CoolColor.rgb/max(WarmColor.rgb,.0001):shadowSide,FaceTint.rgb/(coolStyle?max(WarmColor.rgb,.0001):float3(1,1,1)),1-step(.5,FaceMatchShadow))),sdfDark')
        code=code.replace('float vrlClean=faceMix;', 'float vrlClean=faceMix*step(.5,FaceClean);')
        code=code.replace('SpecularStrength*(1-clothCoverage)*(1-faceMix);','SpecularStrength*(1-clothCoverage)*(1-faceMix*step(.5,FaceClean));')
        code=code.replace('// VRL Rig end','''capBase=lerp(capBase,shaded*lerp(DarkGrade.rgb,LightGrade.rgb,lightBand)+vrlBase*ambientTint*cleanSky*AmbientStrength,vrlClean);
debugRim*=1-vrlClean;
debugSpec*=1-vrlClean;
// VRL Rig end''',1)
        code=code.replace('shaded+=hairLight;', 'shaded+=hairLight*(1-vrlClean);')
        code=code.replace('return debugSpec+hairLight;', 'return debugSpec+hairLight*(1-vrlClean);')
        assert 'FaceRampPoint,faceMix' in code and code.count('float customFace=')==1
        assert 'capBase=lerp(capBase,shaded*' in code and 'FaceEnabled' in code
    code=body_controls(code,body_skin)
    defaults=dict(AmbientStrength=.5, Fill=0., Threshold=.25, Softness=.05, SkinAmount=0., Scatter=.18, SkinWidth=.45, Transmission=.4)
    for expr in M.get_inputs_for_material_expression(mat,node):
        if isinstance(expr,ue.MaterialExpressionScalarParameter):
            key=str(expr.get_editor_property('parameter_name'))
            if key in defaults: expr.set_editor_property('default_value',defaults[key])
        elif isinstance(expr,ue.MaterialExpressionVectorParameter) and str(expr.get_editor_property('parameter_name'))=='Warmth':
            expr.set_editor_property('default_value',ue.LinearColor(1,((.38+.055)/1.055)**2.4,((.25+.055)/1.055)**2.4,1))
        elif isinstance(expr,ue.MaterialExpressionTextureSampleParameter2D) and str(expr.get_editor_property('parameter_name')) in ('SkinMask','ThinMap'):
            expr.set_editor_property('texture',linear_texture('T_HairWhite'))
            expr.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            expr.set_editor_property('sampler_source',ue.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    node.set_editor_property('code',feature+normal_pass+emission+debug_pass+normals+code)
    ensure_surface_mask(mat,node)
    extend_cast(mat,node)
    extend_extra(mat,node)


def extend_live(mat,custom):
    pins=list(custom.get_editor_property('inputs'))
    if any(str(pin.get_editor_property('input_name'))=='FringeLive' for pin in pins):
        return
    n=M.create_material_expression(mat,ue.MaterialExpressionTextureObjectParameter,-1450,20900)
    n.set_editor_property('parameter_name','FringeLive')
    n.set_editor_property('texture',ue.load_asset('/VRLStylized/Core/T_VRLFaceSDF'))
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
                FringeSoftness=1.8,FringeProtection=.75,FringeTint=(.72,.53,.68),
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
            n.set_editor_property('texture',ue.load_asset('/VRLStylized/Core/T_VRLFaceSDF'))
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
    n.set_editor_property('texture',ue.load_asset('/VRLStylized/Core/T_VRLFaceSDF'))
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
    mat.set_editor_property("used_with_skeletal_mesh",True)
    mat.set_editor_property("used_with_morph_targets",True)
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
    for key, value in dict(Threshold=.25, Softness=.05, FaceOffset=0.0,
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
        for key, value in dict(Threshold=.25, Softness=.05).items():
            inputs[key].set_editor_property("default_value", value)
        for key, value in dict(SkinAmount=0., RampStrength=1., RampStart=.44, RampPivot=.55,
                               SkinWidth=.45, Scatter=.18, Transmission=.4, LineWidth=7.9,
                               LineFeather=.69, LineOpacity=.56, Fill=0., KeyStrength=1.).items():
            parameter(key, ue.MaterialExpressionScalarParameter, value)
        for key, rgb in dict(Warmth=(1,.38,.25),LineColor=(1,.7621176,.7150943)).items():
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
    ue.log("VRL Toon created under /VRLStylized/Core")


if __name__ == "__main__":
    if not A.does_asset_exist(master):
        build()
    if not A.does_asset_exist(master + "_Auto"):
        build(convert=True)
    if not A.does_asset_exist(folder + "/M_VRLBodySkin"):
        build(body=True)







