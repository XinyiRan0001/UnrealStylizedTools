Texture2D FaceMap;
SamplerState FaceMapSampler;
#define Texture2DSampleLevel(T,S,U,M) T.SampleLevel(S,U,M)
cbuffer TestParams {
 float3 LightWS,HeadForward,HeadRight,ShadowTint;
 float Softness,Threshold,VerticalInfluence,FaceOffset,FaceWeight;
};
float3 Toon(float2 UV,float3 NormalWS,float3 Albedo) {
#include "../Plugins/VRLStylized/Shaders/Toon.ush"
}
float4 main(float2 uv:TEXCOORD0,float3 n:NORMAL,float3 c:COLOR):SV_Target {
 return float4(Toon(uv,n,c),1);
}
