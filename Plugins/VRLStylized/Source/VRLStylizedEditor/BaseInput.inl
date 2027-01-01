// Read only the base-colour channel. Do not substitute normal, ORM or emissive maps.
struct FVRLBaseInput
{
    static bool SupportsBlend(EBlendMode Mode){
        return Mode==BLEND_Opaque || Mode==BLEND_Masked || Mode==BLEND_Translucent;
    }
    UTexture* Image=nullptr;
    FLinearColor Tint=FLinearColor::White;
    bool HasTint=false;

    static FString Key(FName Name){
        FString S=Name.ToString().ToLower();
        for(auto Sep:{TEXT("_"),TEXT(" "),TEXT("-"),TEXT(".")})S.ReplaceInline(Sep,TEXT(""));
        return S;
    }
    bool ReadNode(UMaterialInterface* M,const FExpressionInput& Input,int Depth){
        auto* E=Input.Expression;
        if(!E || Input.OutputIndex!=0 || Depth>4)return false;
        if(auto* Mul=Cast<UMaterialExpressionMultiply>(E))
            return ReadNode(M,Mul->A,Depth+1) && ReadNode(M,Mul->B,Depth+1);
        if(auto* Sample=Cast<UMaterialExpressionTextureSample>(E)){
            if(Image || Sample->TextureObject.Expression || Sample->Coordinates.Expression)return false;
            if(auto* Param=Cast<UMaterialExpressionTextureSampleParameter>(Sample))
                return M->GetTextureParameterValue(FMaterialParameterInfo(Param->ParameterName),Image) && Image;
            Image=Sample->Texture;
            return Image!=nullptr;
        }
        FLinearColor Value;
        if(auto* Color=Cast<UMaterialExpressionConstant3Vector>(E))Value=Color->Constant;
        else if(auto* Param=Cast<UMaterialExpressionVectorParameter>(E)){
            if(!M->GetVectorParameterValue(FMaterialParameterInfo(Param->ParameterName),Value))return false;
        }else return false;
        Tint*=Value; HasTint=true;
        return true;
    }
    bool Read(UMaterialInterface* M){
        if(!M || !M->GetMaterial())return false;
        if(auto* Input=M->GetMaterial()->GetExpressionInputForProperty(MP_BaseColor)){
            FVRLBaseInput Direct;
            if(Direct.ReadNode(M,*Input,0)){*this=Direct;return true;}
        }
        TArray<FMaterialParameterInfo> Names;
        TArray<FGuid> Ids;
        M->GetAllTextureParameterInfo(Names,Ids);
        for(auto Alias:{TEXT("basecolortexture"),TEXT("basecolourtexture"),TEXT("basetexture"),TEXT("basecolormap"),
            TEXT("albedo"),TEXT("albedomap"),TEXT("albedotexture"),TEXT("basecolor"),TEXT("basecolour"),TEXT("diffusetexture"),
            TEXT("diffusemap"),TEXT("diffuse"),TEXT("maintex"),TEXT("maintexture"),TEXT("basemap"),TEXT("coloratlas")}){
            for(auto& Info:Names)if(Info.Association==EMaterialParameterAssociation::GlobalParameter && Key(Info.Name)==Alias &&
                M->GetTextureParameterValue(Info,Image) && Image)break;
            if(Image)break;
        }
        Names.Reset();Ids.Reset();
        M->GetAllVectorParameterInfo(Names,Ids);
        for(auto Alias:{TEXT("basecolorfactor"),TEXT("basecolourfactor"),TEXT("basetint"),TEXT("basecolor"),TEXT("basecolour"),
            TEXT("basecolortint"),TEXT("albedotint"),TEXT("albedocolor"),TEXT("diffusecolor"),TEXT("diffusetint"),TEXT("tint"),TEXT("color"),TEXT("colour")}){
            for(auto& Info:Names)if(Info.Association==EMaterialParameterAssociation::GlobalParameter && Key(Info.Name)==Alias &&
                M->GetVectorParameterValue(Info,Tint)){HasTint=true;break;}
            if(HasTint)break;
        }
        return Image || HasTint;
    }
    bool Compatible()const{
        return !Image || (Image->IsA<UTexture2D>() && Image->SRGB && !Image->VirtualTextureStreaming);
    }
};
