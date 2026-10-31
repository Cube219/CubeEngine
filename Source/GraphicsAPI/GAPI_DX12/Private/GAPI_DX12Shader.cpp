#include "GAPI_DX12Shader.h"

#include "DX12Device.h"
#include "DX12Utility.h"
#include "GAPI_Pipeline.h"
#include "SlangHelper.h"

namespace cube
{
    namespace gapi
    {
        

        DX12Shader::DX12Shader(const ShaderCreateInfo& createInfo, DX12Device& device, DX12ShaderCompilerResult&& result, StringView warningMessage, StringView errorMessage, Vector<platform::FilePath>&& dependencyFilePaths)
            : mShaderByteCode(std::move(result.shader))
        {
            mCreated = mShaderByteCode.GetSize() > 0;
            mWarningMessage = warningMessage;
            mErrorMessage = errorMessage;
            mDependencyFilePaths = std::move(dependencyFilePaths);

            mReflection = std::move(result.reflection);
            mThreadGroupSizeX = mReflection.threadGroupSizeX;
            mThreadGroupSizeY = mReflection.threadGroupSizeY;
            mThreadGroupSizeZ = mReflection.threadGroupSizeZ;

            mContentHash = result.contentHash;

            if (createInfo.type == ShaderType::RayGen || createInfo.type == ShaderType::HitGroup || createInfo.type == ShaderType::Miss)
            {
                FrameWindowsString exportName;

                ShaderStateObjectCreateInfo stateObjectCreateInfo = ShaderStateObjectCreateInfo{
                    .type = createInfo.type,
                    .shaderByteCode = mShaderByteCode,
                    .shaderContentHash = mContentHash,
                    .entryPoint = createInfo.entryPoint,
                    .entryPoint2 = createInfo.entryPoint2,
                    .pOutExportName = &exportName,
                };
                mRayTracingStateObject = CreateRayTracingStateObject(device, &stateObjectCreateInfo, nullptr,
                    createInfo.maxPayloadSize, createInfo.maxAttributeSize, createInfo.maxTraceRecursionSize);
                SET_DEBUG_NAME_FORMAT(mRayTracingStateObject, "{0}_StateObject", createInfo.debugName);

                ComPtr<ID3D12StateObjectProperties> stateObjectProperties;
                CHECK_HR(mRayTracingStateObject->QueryInterface(IID_PPV_ARGS(&stateObjectProperties)));
                mShaderId = reinterpret_cast<Uint64>(stateObjectProperties->GetShaderIdentifier(exportName.c_str()));
                CHECK(mShaderId != 0);
            }
        }

        DX12Shader::~DX12Shader()
        {
            mShaderByteCode.Release();
        }
    } // namespace gapi
} // namespace cube
