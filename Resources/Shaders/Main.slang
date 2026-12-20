import Global;
import Light;
import MainInterface;
import Material;
import View;

ParameterBlock<GlobalShaderParameterList> globalParams;
ParameterBlock<ViewShaderParameterList> viewParams;
ParameterBlock<LightShaderParameterList> lightParams;
ParameterBlock<ObjectShaderParameterList> perObjectParams;
ParameterBlock<SubMeshShaderParameterList> subMeshObjectParams;
ParameterBlock<MaterialShaderParameterList> materialParams;
ParameterBlock<EnvironmentMapLightShaderParameterList> envMapParams;

extern struct MaterialCode : IMaterialCode;

struct PSOutput
{
    float4 color;
};

[shader("vertex")]
PSInput VSMain(uint vertexId : SV_VertexID)
{
    uint vbOffset = subMeshObjectParams.vertexBufferOffset;
    Vertex v = Vertex(perObjectParams.vertexBuffer, vbOffset + vertexId, perObjectParams.useFP16);

    PSInput output;

    output.position = mul(mul(float4(v.position, 1), perObjectParams.transform), viewParams.worldToClip);
    output.worldPosition = mul(float4(v.position, 1), perObjectParams.transform);
    output.normal = normalize(mul(v.normal, (float3x3)perObjectParams.invTransposedTransform));
    output.tangent.xyz = normalize(mul(v.tangent.xyz, (float3x3)perObjectParams.transform));
    output.tangent.w = v.tangent.w;
    output.uv = v.uv;

    return output;
}

[shader("pixel")]
PSOutput PSMain(PSInput input) : SV_TARGET
{
    MaterialInfo materialInfo = materialParams.materialInfos[subMeshObjectParams.materialSlot];

    MaterialCode code;
    MaterialInput materialInput = code.GetMaterialInput(materialInfo, input);
    MaterialValue materialValue = MaterialValue(materialInput);

    if (materialInfo.IsMask())
    {
        if (materialValue.alpha < materialInfo.alphaCutoff)
        {
            discard;
        }
    }

    float3 normal = input.normal;
    float3 tangent = input.tangent.xyz;
    float3 bitangent = normalize(cross(normal, tangent) * input.tangent.w);

    float3x3 TBN = float3x3(tangent, bitangent, normal);
    normal = normalize(mul(materialValue.normal, TBN));

    float3 worldPosition = input.worldPosition.xyz / input.worldPosition.w;

    float3 view = normalize(viewParams.viewPosition - worldPosition);

    float3 color = 0;
    if (lightParams.isDirectionalLightEnabled)
    {
        DirectionalLight directionalLight = DirectionalLight(normalize(lightParams.directionalLightDirection), lightParams.directionalLightIntensity);
        color += directionalLight.CalculateLight(view, normal, worldPosition, materialValue);
    }

    for (uint i = 0; i < lightParams.numPointLights; ++i)
    {
        PointLightInfo pointLightInfo = lightParams.pointLightInfos[i];
        PointLight pointLight = PointLight(pointLightInfo.position.xyz, pointLightInfo.intensity.xyz);
        color += pointLight.CalculateLight(view, normal, worldPosition, materialValue);
    }

    if (envMapParams.isEnvironmentMapLightEnabled)
    {
        EnvironmentMapLight envMapLight = EnvironmentMapLight(
            envMapParams.diffuseIrradianceMap,
            envMapParams.integratedBRDFLUT,
            envMapParams.prefilterMap,
            envMapParams.prefilterSampler,
            envMapParams.prefilterMapMipLevels
        );
        color += envMapLight.CalculateLight(view, normal, worldPosition, materialValue);
    }

    color += materialValue.emissive;

    PSOutput output;
    output.color = float4(color, 1);

    return output;
}
