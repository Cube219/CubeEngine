#pragma once

#include "EngineHeader.h"

#include "DebugView/RayTracingDebugView.h"
#include "GAPI.h"
#include "GAPI_Texture.h"
#include "LightManager.h"
#include "Matrix.h"
#include "Platform/DLib.h"
#include "RenderCore/Material.h"
#include "RenderCore/Pipeline.h"
#include "RenderCore/ResourceManager.h"
#include "RenderCore/SamplerManager.h"
#include "RenderCore/Shader.h"
#include "RenderCore/ShaderParameter.h"
#include "RenderCore/Texture.h"
#include "RenderCore/TextureManager.h"
#include "RenderCore/UploadManager.h"
#include "RenderUtils.h"
#include "TextureViewer.h"
#include "Tonemap.h"

namespace cube
{
    class GraphicsPipeline;
    class Material;
    class Mesh;
    class MeshData;
    class RenderView;
    class RGBuilder;
    class Scene;
    class Shader;

    class GlobalShaderParameterList : public ShaderParameterList
    {
        CUBE_BEGIN_SHADER_PARAMETER_LIST(GlobalShaderParameterList)
        CUBE_END_SHADER_PARAMETER_LIST
    };

    class ObjectShaderParameterList : public ShaderParameterList
    {
        CUBE_BEGIN_SHADER_PARAMETER_LIST(ObjectShaderParameterList)
            CUBE_SHADER_PARAMETER(Matrix, transform)
            CUBE_SHADER_PARAMETER(Matrix, invTransform)
            CUBE_SHADER_PARAMETER(Matrix, invTransposedTransform)
            CUBE_SHADER_PARAMETER(RGBufferSRVHandle, vertexBuffer)
            CUBE_SHADER_PARAMETER(bool, useFP16)
        CUBE_END_SHADER_PARAMETER_LIST
    };

    class SubMeshShaderParameterList : public ShaderParameterList
    {
        CUBE_BEGIN_SHADER_PARAMETER_LIST(SubMeshShaderParameterList)
            CUBE_SHADER_PARAMETER(int, vertexBufferOffset)
            CUBE_SHADER_PARAMETER(int, materialSlot)
        CUBE_END_SHADER_PARAMETER_LIST
    };

    class Renderer
    {
    public:
        Renderer();
        ~Renderer() = default;

        void Initialize(gapi::GAPIName gAPIName, const ImGUIContext& imGUIContext, Uint32 numGPUSync = 3);
        void Shutdown(const ImGUIContext& imGUIContext);

        void OnLoopImGUIContent();
        void BeginImGUI();
        void RenderAndPresent();

        GAPI& GetGAPI() const { return *mGAPI; }
        UploadManager& GetUploadManager() { return mUploadManager; }
        ShaderParameterListManager& GetShaderParameterListManager() { return mShaderParameterListManager; }
        ShaderManager& GetShaderManager() { return mShaderManager; }
        TextureManager& GetTextureManager() { return mTextureManager; }
        SamplerManager& GetSamplerManager() { return mSamplerManager; }
        PipelineManager& GetPipelineManager() { return mPipelineManager; }
        MaterialManager& GetMaterialManager() { return mMaterialManager; }
        ResourceManager& GetResourceManager() { return mResourceManager; }

        TextureViewer& GetTextureViewer() { return mTextureViewer; }
        RenderUtils& GetRenderUtils() { return mRenderUtils; }

        bool IsDrawInWireframe() const { return mWireframe; }

        SharedPtr<Mesh> GetBoxMesh() const { return mBoxMesh; }
        SharedPtr<Material> GetDefaultMaterial() const { return mDefaultMaterial; }
        SharedPtr<TextureResource> GetDummyBlackTexture2D() const { return mDummyBlackTexture2D; }
        SharedPtr<gapi::TextureSRV> GetDummyBlackTexture2DSRV() const { return mDummyBlackTexture2DSRV; }
        SharedPtr<TextureResource> GetDummyWhiteTexture2D() const { return mDummyWhiteTexture2D; }
        SharedPtr<gapi::TextureSRV> GetDummyWhiteTexture2DSRV() const { return mDummyWhiteTexture2DSRV; }
        SharedPtr<TextureResource> GetDummyBlackTextureCube() const { return mDummyBlackTextureCube; }
        SharedPtr<gapi::TextureSRV> GetDummyBlackTextureCubeSRV() const { return mDummyBlackTextureCubeSRV; }

        gapi::ElementFormat GetBackbufferFormat() const { return mBackbufferFormat; }
        gapi::ElementFormat GetDepthStencilFormat() const { return mDepthStencilFormat; }

        void SetRenderView(SharedPtr<RenderView> renderView);

        SharedPtr<RenderView> GetRenderView() const;

        float GetGPUTimeMS() const;
        Uint64 GetCurrentRenderingFrame() const { return mCurrentRenderingFrame; };

    private:
        void RenderImpl(RGBuilder& builder);

        void ResizeSwapChainIfNeeded();

        bool RenderDebugView(RGBuilder& builder, RGTextureHandle colorTexture, RGTextureHandle depthStencilTexture);
        void RenderMainPass(RGBuilder& builder, RGTextureHandle colorTexture, RGTextureHandle depthStencilTexture);

        void LoadResources();
        void ClearResources();

        SharedPtr<platform::DLib> mGAPI_DLib;
        SharedPtr<GAPI> mGAPI;

        Uint32 mNumGPUSync;
        Uint64 mCurrentRenderingFrame;

        UploadManager mUploadManager;
        ShaderParameterListManager mShaderParameterListManager;
        ShaderManager mShaderManager;
        TextureManager mTextureManager;
        SamplerManager mSamplerManager;
        PipelineManager mPipelineManager;
        MaterialManager mMaterialManager;
        LightManager mLightManager;

        Tonemap mTonemap;
        RenderUtils mRenderUtils;
        ResourceManager mResourceManager;

        TextureViewer mTextureViewer;
        RayTracingDebugView mRayTracingDebugView;

        bool mRenderImGUI;

        SharedPtr<RenderView> mRenderView;

        SharedPtr<gapi::CommandList> mCommandList;

        SharedPtr<gapi::SwapChain> mSwapChain;
        Uint32 mBackbufferWidth;
        Uint32 mBackbufferHeight;
        SharedPtr<gapi::Texture> mCurrentBackbuffer;
        gapi::ElementFormat mBackbufferFormat;
        gapi::ElementFormat mColorFormat;
        gapi::ElementFormat mDepthStencilFormat;

        SharedPtr<Material> mDefaultMaterial;

        SharedPtr<TextureResource> mDummyBlackTexture2D;
        SharedPtr<gapi::TextureSRV> mDummyBlackTexture2DSRV;
        SharedPtr<TextureResource> mDummyWhiteTexture2D;
        SharedPtr<gapi::TextureSRV> mDummyWhiteTexture2DSRV;
        SharedPtr<TextureResource> mDummyBlackTextureCube;
        SharedPtr<gapi::TextureSRV> mDummyBlackTextureCubeSRV;

        bool mShowAxis = true;
        bool mWireframe = false;
        SharedPtr<Mesh> mBoxMesh;
        Matrix mXAxisTransformMatrix;
        SharedPtr<Material> mXAxisMaterial;

        Matrix mYAxisTransformMatrix;
        SharedPtr<Material> mYAxisMaterial;

        Matrix mZAxisTransformMatrix;
        SharedPtr<Material> mZAxisMaterial;

        bool mShowRayTracingDebugView = false;
    };
} // namespace cube
