#pragma once

#include "DX12Header.h"

#include "GAPI_Shader.h"

#include "DX12APIObject.h"
#include "DX12ShaderCompiler.h"

namespace cube
{
    class DX12Device;

    namespace gapi
    {
        class DX12Shader : public Shader, public DX12APIObject
        {
        public:
            DX12Shader(const ShaderCreateInfo& createInfo, DX12Device& device, DX12ShaderCompilerResult&& result, StringView warningMessage, StringView errorMessage, Vector<platform::FilePath>&& dependencyFilePaths);
            virtual ~DX12Shader();

            BlobView GetShaderByteCode() const { return mShaderByteCode; }

            Uint32 GetMaxPayloadSize() const { return mMaxPayloadSize; }
            Uint32 GetMaxAttributeSize() const { return mMaxAttributeSize; }
            Uint32 GetMaxTraceRecursionSize() const { return mMaxTraceRecursionSize; }
            ComPtr<ID3D12StateObject>& GetRayTracingStateObject() { return mRayTracingStateObject; }

        private:
            Blob mShaderByteCode;

            Uint32 mMaxPayloadSize = 32;
            Uint32 mMaxAttributeSize = 32;
            Uint32 mMaxTraceRecursionSize = 1;
            ComPtr<ID3D12StateObject> mRayTracingStateObject;
        };
    } // namespace gapi
} // namespace cube
