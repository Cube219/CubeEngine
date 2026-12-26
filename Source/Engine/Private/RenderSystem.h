#pragma once

#include "EngineHeader.h"

#include "GAPI.h"
#include "GAPI_Texture.h"
#include "Platform/DLib.h"
#include "RenderCore/Material.h"
#include "RenderCore/Mesh.h"
#include "RenderCore/Pipeline.h"
#include "RenderCore/ResourceManager.h"
#include "RenderCore/SamplerManager.h"
#include "RenderCore/Shader.h"
#include "RenderCore/ShaderParameter.h"
#include "RenderCore/Texture.h"
#include "RenderCore/TextureManager.h"
#include "RenderCore/UploadManager.h"

namespace cube
{
    namespace gapi
    {
        class CommandList;
        class SwapChain;
    } // namespace gapi

    class Renderer;

    class RenderSystem
    {
    public:
        RenderSystem() = delete;
        ~RenderSystem() = delete;

        struct InitializeInfo
        {
            gapi::GAPIName gapiName;
            const ImGUIContext& imGUIContext;
            Uint32 numGPUSync = 3;
        };

        static void Initialize(const InitializeInfo& initInfo);
        static void Shutdown();

        static void BeginImGUI();
        static void OnLoopImGUIContent();

        static void BeginFrame();
        static void Render();
        static void EndFrame();

        static GAPI& GetGAPI() { return *mGAPI; }

        static Renderer* GetRenderer() { return mRenderer.get(); }

        static UploadManager& GetUploadManager() { return mUploadManager; }
        static ShaderParameterListManager& GetShaderParameterListManager() { return mShaderParameterListManager; }
        static ShaderManager& GetShaderManager() { return mShaderManager; }
        static TextureManager& GetTextureManager() { return mTextureManager; }
        static SamplerManager& GetSamplerManager() { return mSamplerManager; }
        static PipelineManager& GetPipelineManager() { return mPipelineManager; }
        static MaterialManager& GetMaterialManager() { return mMaterialManager; }
        static ResourceManager& GetResourceManager() { return mResourceManager; }

        static SharedPtr<gapi::Texture> GetCurrentBackbuffer() { return mCurrentBackbuffer; }
        static gapi::ElementFormat GetBackbufferFormat() { return mBackbufferFormat; }

        static Uint64 GetCurrentRenderingFrame() { return mCurrentRenderingFrame; }
        static Uint32 GetNumGPUSync() { return mNumGPUSync; }

        static float GetGPUTimeMS();

        static SharedPtr<Mesh> GetBoxMesh() { return mBoxMesh; }
        static SharedPtr<Material> GetDefaultMaterial() { return mDefaultMaterial; }
        static SharedPtr<TextureResource> GetDummyBlackTexture2D() { return mDummyBlackTexture2D; }
        static SharedPtr<gapi::TextureSRV> GetDummyBlackTexture2DSRV() { return mDummyBlackTexture2DSRV; }
        static SharedPtr<TextureResource> GetDummyWhiteTexture2D() { return mDummyWhiteTexture2D; }
        static SharedPtr<gapi::TextureSRV> GetDummyWhiteTexture2DSRV() { return mDummyWhiteTexture2DSRV; }
        static SharedPtr<TextureResource> GetDummyBlackTextureCube() { return mDummyBlackTextureCube; }
        static SharedPtr<gapi::TextureSRV> GetDummyBlackTextureCubeSRV() { return mDummyBlackTextureCubeSRV; }

    private:
        static void ResizeSwapChainIfNeeded();

        static void LoadDefaultResources();
        static void ClearDefaultResources();

        static SharedPtr<platform::DLib> mGAPI_DLib;
        static SharedPtr<GAPI> mGAPI;
        static ImGUIContext mImGUIContext;

        static Uint32 mNumGPUSync;
        static Uint64 mCurrentRenderingFrame;
        static bool mRenderImGUI;

        static UploadManager mUploadManager;
        static ShaderParameterListManager mShaderParameterListManager;
        static ShaderManager mShaderManager;
        static TextureManager mTextureManager;
        static SamplerManager mSamplerManager;
        static PipelineManager mPipelineManager;
        static MaterialManager mMaterialManager;
        static ResourceManager mResourceManager;

        static UniquePtr<Renderer> mRenderer;

        static SharedPtr<gapi::CommandList> mCommandList;

        static SharedPtr<gapi::SwapChain> mSwapChain;
        static Uint32 mBackbufferWidth;
        static Uint32 mBackbufferHeight;
        static SharedPtr<gapi::Texture> mCurrentBackbuffer;
        static gapi::ElementFormat mBackbufferFormat;

        static SharedPtr<Material> mDefaultMaterial;
        static SharedPtr<Mesh> mBoxMesh;

        static SharedPtr<TextureResource> mDummyBlackTexture2D;
        static SharedPtr<gapi::TextureSRV> mDummyBlackTexture2DSRV;
        static SharedPtr<TextureResource> mDummyWhiteTexture2D;
        static SharedPtr<gapi::TextureSRV> mDummyWhiteTexture2DSRV;
        static SharedPtr<TextureResource> mDummyBlackTextureCube;
        static SharedPtr<gapi::TextureSRV> mDummyBlackTextureCubeSRV;
    };
} // namespace cube
