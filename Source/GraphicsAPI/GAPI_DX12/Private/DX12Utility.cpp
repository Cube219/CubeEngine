#include "DX12Utility.h"

#include "DX12Device.h"
#include "GAPI_DX12Shader.h"
#include "GAPI_DX12Pipeline.h"

namespace cube
{
    ComPtr<ID3D12StateObject> CreateRayTracingStateObject(
        DX12Device& device,
        const ShaderStateObjectCreateInfo* shaderCreateInfo,
        const RayTracingPipelineStateObjectCreateInfo* pipelineCreateInfo,

        Uint32 maxPayloadSize,
        Uint32 maxAttributeSize,
        Uint32 maxTraceRecursionSize)
    {
        FrameAllocationScope scope;

        FrameVector<D3D12_STATE_SUBOBJECT> subobjects;

        // Setup common subobjects for ray tracing.
        D3D12_GLOBAL_ROOT_SIGNATURE globalRootSignature;
        globalRootSignature.pGlobalRootSignature = device.GetShaderParameterHelper().GetRootSignature();
        subobjects.push_back({
            .Type = D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE,
            .pDesc = &globalRootSignature,
        });

        D3D12_RAYTRACING_SHADER_CONFIG shaderConfig;
        shaderConfig.MaxPayloadSizeInBytes = maxPayloadSize;
        shaderConfig.MaxAttributeSizeInBytes = maxAttributeSize;
        subobjects.push_back({
            .Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG,
            .pDesc = &shaderConfig,
        });

        D3D12_RAYTRACING_PIPELINE_CONFIG pipelineConfig;
        pipelineConfig.MaxTraceRecursionDepth = maxTraceRecursionSize;
        subobjects.push_back({
            .Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG,
            .pDesc = &pipelineConfig,
        });

        // Setup each state subobjects.
        // TODO: local root signature
        D3D12_STATE_OBJECT_TYPE stateObjectType = {};

        D3D12_DXIL_LIBRARY_DESC libraryDesc = {};
        FrameVector<D3D12_EXPORT_DESC> exportDescs;

        Array<FrameWindowsString, 2> entryNames;
        Array<FrameWindowsString, 2> exportNames;

        FrameWindowsString hitGroupExportName;
        D3D12_HIT_GROUP_DESC hitGroupDesc = {};

        FrameVector<D3D12_EXISTING_COLLECTION_DESC> existingCollectionDescs;
        if (shaderCreateInfo)
        {
            stateObjectType = D3D12_STATE_OBJECT_TYPE_COLLECTION;

            if (!(shaderCreateInfo->entryPoint.empty()))
            {
                entryNames[0] = FrameWindowsString(shaderCreateInfo->entryPoint.begin(), shaderCreateInfo->entryPoint.end());
                exportNames[0] = Format<FrameWindowsString>(WINDOWS_T("{0}_{1}"), shaderCreateInfo->entryPoint, shaderCreateInfo->shaderContentHash);

                exportDescs.push_back(D3D12_EXPORT_DESC{
                    .Name = entryNames[0].c_str(),
                    .ExportToRename = exportNames[0].c_str(),
                    .Flags = D3D12_EXPORT_FLAG_NONE,
                });
            }
            if (!(shaderCreateInfo->entryPoint2.empty()))
            {
                entryNames[1] = FrameWindowsString(shaderCreateInfo->entryPoint2.begin(), shaderCreateInfo->entryPoint2.end());
                exportNames[1] = Format<FrameWindowsString>(WINDOWS_T("{0}_{1}"), shaderCreateInfo->entryPoint2, shaderCreateInfo->shaderContentHash);

                exportDescs.push_back(D3D12_EXPORT_DESC{
                    .Name = entryNames[1].c_str(),
                    .ExportToRename = exportNames[1].c_str(),
                    .Flags = D3D12_EXPORT_FLAG_NONE,
                });
            }
            CHECK(!exportDescs.empty());

            libraryDesc.DXILLibrary.pShaderBytecode = shaderCreateInfo->shaderByteCode.GetData();
            libraryDesc.DXILLibrary.BytecodeLength = shaderCreateInfo->shaderByteCode.GetSize();
            libraryDesc.NumExports = static_cast<UINT>(exportDescs.size());
            libraryDesc.pExports = exportDescs.data();

            if (shaderCreateInfo->type == gapi::ShaderType::HitGroup)
            {
                hitGroupExportName = Format<FrameWindowsString>(WINDOWS_T("HitGroup_{0}"), shaderCreateInfo->shaderContentHash);
                hitGroupDesc.HitGroupExport = hitGroupExportName.c_str();
                hitGroupDesc.Type = D3D12_HIT_GROUP_TYPE_TRIANGLES;
                hitGroupDesc.AnyHitShaderImport = !exportNames[0].empty() ? exportNames[0].c_str() : nullptr;
                hitGroupDesc.ClosestHitShaderImport = !(exportNames[1].empty()) ? exportNames[1].c_str() : nullptr;
                hitGroupDesc.IntersectionShaderImport = nullptr;

                *(shaderCreateInfo->pOutExportName) = hitGroupExportName;
            }
            else
            {
                CHECK_FORMAT(!exportNames[0].empty(), "Shader entry point must be provided for non-hit group shader.");
                *(shaderCreateInfo->pOutExportName) = exportNames[0];
            }
        }
        else if (pipelineCreateInfo)
        {
            stateObjectType = D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE;

            for (ID3D12StateObject* stateObject : pipelineCreateInfo->collectionStateObjects)
            {
                existingCollectionDescs.push_back(D3D12_EXISTING_COLLECTION_DESC{
                    .pExistingCollection = stateObject,
                    .NumExports = 0,
                    .pExports = nullptr,
                });
            }
        }
        else
        {
            NO_ENTRY_FORMAT("You must provide either shader or pipeline creation info.");
        }

        if (libraryDesc.NumExports > 0)
        {
            subobjects.push_back(D3D12_STATE_SUBOBJECT{
                .Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY,
                .pDesc = &libraryDesc,
            });
        }
        if (hitGroupDesc.HitGroupExport)
        {
            subobjects.push_back(D3D12_STATE_SUBOBJECT{
                .Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP,
                .pDesc = &hitGroupDesc
            });
        }
        for (D3D12_EXISTING_COLLECTION_DESC& existingCollectionDesc : existingCollectionDescs)
        {
            subobjects.push_back(D3D12_STATE_SUBOBJECT{
                .Type = D3D12_STATE_SUBOBJECT_TYPE_EXISTING_COLLECTION,
                .pDesc = &existingCollectionDesc
            });
        }

        D3D12_STATE_OBJECT_DESC stateObjectDesc = {};
        stateObjectDesc.Type = stateObjectType;
        stateObjectDesc.NumSubobjects = static_cast<UINT>(subobjects.size());
        stateObjectDesc.pSubobjects = subobjects.data();

        ComPtr<ID3D12StateObject> stateObject;
        CHECK_HR(device.GetDevice()->CreateStateObject(&stateObjectDesc, IID_PPV_ARGS(&stateObject)));

        return stateObject;
    }
} // namespace cube
