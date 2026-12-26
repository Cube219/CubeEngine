#include "RenderSystem.h"

#include "imgui.h"

#include "Checker.h"
#include "GAPI_CommandList.h"
#include "GAPI_SwapChain.h"
#include "Logger.h"
#include "Platform/FileSystem.h"
#include "Platform/Platform.h"
#include "RenderCore/MeshHelper.h"
#include "Renderer/Renderer.h"

namespace cube
{
    SharedPtr<platform::DLib> RenderSystem::mGAPI_DLib;
    SharedPtr<GAPI> RenderSystem::mGAPI;
    ImGUIContext RenderSystem::mImGUIContext;

    Uint32 RenderSystem::mNumGPUSync = 0;
    Uint64 RenderSystem::mCurrentRenderingFrame = 0;
    bool RenderSystem::mRenderImGUI = false;

    UploadManager RenderSystem::mUploadManager;
    ShaderParameterListManager RenderSystem::mShaderParameterListManager;
    ShaderManager RenderSystem::mShaderManager;
    TextureManager RenderSystem::mTextureManager;
    SamplerManager RenderSystem::mSamplerManager;
    PipelineManager RenderSystem::mPipelineManager;
    MaterialManager RenderSystem::mMaterialManager;
    ResourceManager RenderSystem::mResourceManager;

    UniquePtr<Renderer> RenderSystem::mRenderer;

    SharedPtr<gapi::CommandList> RenderSystem::mCommandList;

    SharedPtr<gapi::SwapChain> RenderSystem::mSwapChain;
    Uint32 RenderSystem::mBackbufferWidth = 0;
    Uint32 RenderSystem::mBackbufferHeight = 0;
    SharedPtr<gapi::Texture> RenderSystem::mCurrentBackbuffer;
    gapi::ElementFormat RenderSystem::mBackbufferFormat = gapi::ElementFormat::Unknown;

    SharedPtr<Material> RenderSystem::mDefaultMaterial;
    SharedPtr<Mesh> RenderSystem::mBoxMesh;

    SharedPtr<TextureResource> RenderSystem::mDummyBlackTexture2D;
    SharedPtr<gapi::TextureSRV> RenderSystem::mDummyBlackTexture2DSRV;
    SharedPtr<TextureResource> RenderSystem::mDummyWhiteTexture2D;
    SharedPtr<gapi::TextureSRV> RenderSystem::mDummyWhiteTexture2DSRV;
    SharedPtr<TextureResource> RenderSystem::mDummyBlackTextureCube;
    SharedPtr<gapi::TextureSRV> RenderSystem::mDummyBlackTextureCubeSRV;

    void RenderSystem::Initialize(const InitializeInfo& initInfo)
    {
        CUBE_LOG(Info, RenderSystem, "Initialize RenderSystem. (GAPI: {0})", GAPINameToString(initInfo.gapiName));

        mNumGPUSync = initInfo.numGPUSync;
        mCurrentRenderingFrame = 0;
        mImGUIContext = initInfo.imGUIContext;

        platform::FilePath dLibPath;
        switch (initInfo.gapiName)
        {
        case gapi::GAPIName::DX12:
            dLibPath = platform::FilePath(CUBE_T("CE-GAPI_DX12"));
            break;
        case gapi::GAPIName::Metal:
            dLibPath = platform::FilePath(CUBE_T("CE-GAPI_Metal"));
            break;

        case gapi::GAPIName::Unknown:
        default:
            CHECK_FORMAT(false, "Invalid GAPIName: {0}", (int)initInfo.gapiName);
            break;
        }

        mGAPI_DLib = platform::Platform::LoadDLib(dLibPath);
        CHECK_FORMAT(mGAPI_DLib, "Cannot load GAPI library! (Name: {0})", dLibPath.ToString());

        using CreateGAPIFunction = GAPI* (*)();
        auto createGAPIFunc = reinterpret_cast<CreateGAPIFunction>(mGAPI_DLib->GetFunction(CUBE_T("CreateGAPI")));
        mGAPI = SharedPtr<GAPI>(createGAPIFunc());

        mGAPI->Initialize(GAPIInitInfo{
            .numGPUSync = mNumGPUSync,
            .enableDebugLayer = true,
            .imGUI = mImGUIContext,
        });

        mBackbufferFormat = gapi::ElementFormat::RGBA8_UNorm;

        mRenderImGUI = (mImGUIContext.context != nullptr);

        mUploadManager.Initialize(mGAPI.get());

        mShaderParameterListManager.Initialize(mGAPI.get(), mNumGPUSync);
        mShaderManager.Initialize(false);
        mTextureManager.Initialize(mGAPI.get(), mNumGPUSync);
        mSamplerManager.Initialize(mGAPI.get());
        mPipelineManager.Initialize();
        mMaterialManager.Initialize();

        mCommandList = mGAPI->CreateCommandList(gapi::CommandListCreateInfo{
            .debugName = CUBE_T("MainCommandList"),
        });

        mBackbufferWidth = platform::Platform::GetWindowWidth();
        mBackbufferHeight = platform::Platform::GetWindowHeight();
        mSwapChain = mGAPI->CreateSwapChain(gapi::SwapChainCreateInfo{
            .width = mBackbufferWidth,
            .height = mBackbufferHeight,
            .vsync = true,
            .backbufferFormat = mBackbufferFormat,
            .backbufferCount = 2,
            .debugName = CUBE_T("MainSwapChain"),
        });

        LoadDefaultResources();

        mRenderer = std::make_unique<Renderer>();
        mRenderer->Initialize();
    }

    void RenderSystem::Shutdown()
    {
        CUBE_LOG(Info, RenderSystem, "Shutdown RenderSystem.");

        mRenderer->Shutdown();
        mRenderer = nullptr;

        mGAPI->WaitAllGPUSync();

        ClearDefaultResources();

        mCurrentBackbuffer = nullptr;
        mSwapChain = nullptr;

        mCommandList = nullptr;

        mMaterialManager.Shutdown();
        mPipelineManager.Shutdown();
        mSamplerManager.Shutdown();
        mTextureManager.Shutdown();
        mShaderManager.Shutdown();
        mShaderParameterListManager.Shutdown();

        mUploadManager.Shutdown();

        mGAPI->Shutdown(mImGUIContext);
        mGAPI = nullptr;
        mGAPI_DLib = nullptr;
    }

    void RenderSystem::BeginImGUI()
    {
        mGAPI->BeginImGUI();
    }

    void RenderSystem::OnLoopImGUIContent()
    {
        if (ImGui::TreeNodeEx("Shader", ImGuiTreeNodeFlags_DefaultOpen))
        {
            if (ImGui::Checkbox("Shader Debug Mode", &mShaderManager.mUseDebugMode))
            {
                mShaderManager.RecompileShaders(true);
            }

            if (ImGui::Button("RecompileShader"))
            {
                mShaderManager.RecompileShaders(false);
            }

            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Renderer", ImGuiTreeNodeFlags_DefaultOpen))
        {
            mRenderer->OnLoopImGUIContent();

            ImGui::TreePop();
        }
    }

    void RenderSystem::BeginFrame()
    {
        mCurrentRenderingFrame++;
        mGAPI->BeginRenderingFrame();
        mShaderParameterListManager.MoveNextFrame();

        ResizeSwapChainIfNeeded();

        mSwapChain->AcquireNextImage();
        mCurrentBackbuffer = mSwapChain->GetCurrentBackbuffer();
        // TODO: Merge all command list and submit at one in each frame.
        //   Check ImGUI comment list.
        mCommandList->Reset();
        {
            mCommandList->Begin();

            mCommandList->SetResourceBarrier({
                .resourceType = gapi::ResourceBarrier::ResourceType::Texture,
                .texture = mCurrentBackbuffer,
                .subresourceIndex = 0,
                .syncSrc = gapi::ResourceSyncFlag::None,
                .syncDst = gapi::ResourceSyncFlag::None,
                .accessSrc = gapi::ResourceAccessFlag::NoAccess,
                .accessDst = gapi::ResourceAccessFlag::NoAccess,
                .layoutSrc = gapi::ResourceLayout::Present,
                .layoutDst = gapi::ResourceLayout::Common_Direct,
            });

            mCommandList->End();
            mCommandList->Submit();
        }

        mGAPI->OnBeforeRender();
    }

    void RenderSystem::Render()
    {
        mRenderer->Render(*mCommandList);
    }

    void RenderSystem::EndFrame()
    {
        mGAPI->OnAfterRender();

        if (mRenderImGUI)
        {
            ImGui::Render();
        }

        mGAPI->OnBeforePresent(mCurrentBackbuffer.get());
        mCommandList->Reset();
        {
            mCommandList->Begin();

            mCommandList->SetResourceBarrier({
                .resourceType = gapi::ResourceBarrier::ResourceType::Texture,
                .texture = mCurrentBackbuffer,
                .subresourceIndex = 0,
                .syncSrc = gapi::ResourceSyncFlag::None,
                .syncDst = gapi::ResourceSyncFlag::None,
                .accessSrc = gapi::ResourceAccessFlag::NoAccess,
                .accessDst = gapi::ResourceAccessFlag::NoAccess,
                .layoutSrc = gapi::ResourceLayout::Common_Direct,
                .layoutDst = gapi::ResourceLayout::Present,
            });

            mCommandList->End();
            mCommandList->Submit();
        }
        mSwapChain->Present();
        mGAPI->OnAfterPresent();

        mGAPI->EndRenderingFrame();
    }

    void RenderSystem::ResizeSwapChainIfNeeded()
    {
        const Uint32 width = platform::Platform::GetWindowWidth();
        const Uint32 height = platform::Platform::GetWindowHeight();

        if (mBackbufferWidth != width || mBackbufferHeight != height)
        {
            mGAPI->WaitAllGPUSync();

            mCurrentBackbuffer = nullptr;
            if (mSwapChain)
            {
                mSwapChain->Resize(width, height);
            }

            mBackbufferWidth = width;
            mBackbufferHeight = height;
        }
    }

    float RenderSystem::GetGPUTimeMS()
    {
        gapi::TimestampRangeList timestampRangeList = mGAPI->GetLastTimestampRangeList();

        const Vector<gapi::TimestampRange>& timestampRanges = timestampRangeList.timestampRanges;
        if (timestampRanges.size() >= 1)
        {
            const Uint64 gpuTime = (timestampRanges[0].endTime - timestampRanges[0].beginTime);
            return static_cast<float>(static_cast<double>(gpuTime) / static_cast<double>(timestampRangeList.frequency) * 1000.0);
        }
        else
        {
            return 0.0f;
        }
    }

    void RenderSystem::LoadDefaultResources()
    {
        // Use default mesh metadata.
        mBoxMesh = std::make_shared<Mesh>(MeshHelper::GenerateBoxMeshData(), MeshMetadata{});
        mDefaultMaterial = Material::Create(CUBE_T("DefaultMaterial"));

        {
            Array<Uint32, 6> dummyValue;
            memset(dummyValue.data(), 0, sizeof(Uint32) * dummyValue.size());
            TextureResourceCreateInfo dummyTextureCreateInfo = {
                .textureInfo = {
                    .format = gapi::ElementFormat::RGBA8_UNorm,
                    .type = gapi::TextureType::Texture2D,
                    .width = 1,
                    .height = 1,
                },
                .data = BlobView(dummyValue.data(), sizeof(Uint32)),
                .bytesPerElement = sizeof(Uint32),
                .debugName = CUBE_T("DummyBlackTexture2D")
            };
            mDummyBlackTexture2D = TextureResource::Create(dummyTextureCreateInfo);
            dummyTextureCreateInfo.textureInfo.type = gapi::TextureType::TextureCube;
            dummyTextureCreateInfo.data = BlobView(dummyValue.data(), sizeof(Uint32) * 6);
            dummyTextureCreateInfo.debugName = CUBE_T("DummyBlackTextureCube");
            mDummyBlackTexture2DSRV = mDummyBlackTexture2D->GetGAPITexture()->CreateSRV({});

            mDummyBlackTextureCube = TextureResource::Create(dummyTextureCreateInfo);
            mDummyBlackTextureCubeSRV = mDummyBlackTextureCube->GetGAPITexture()->CreateSRV({});

            memset(dummyValue.data(), 0xFF, sizeof(Uint32) * dummyValue.size());
            dummyTextureCreateInfo.textureInfo.type = gapi::TextureType::Texture2D;
            dummyTextureCreateInfo.data = BlobView(dummyValue.data(), sizeof(Uint32));
            dummyTextureCreateInfo.debugName = CUBE_T("DummyWhiteTexture2D");
            mDummyWhiteTexture2D = TextureResource::Create(dummyTextureCreateInfo);
            mDummyWhiteTexture2DSRV = mDummyWhiteTexture2D->GetGAPITexture()->CreateSRV({});
        }
    }

    void RenderSystem::ClearDefaultResources()
    {
        mDummyWhiteTexture2DSRV = nullptr;
        mDummyWhiteTexture2D = nullptr;
        mDummyBlackTextureCubeSRV = nullptr;
        mDummyBlackTextureCube = nullptr;
        mDummyBlackTexture2DSRV = nullptr;
        mDummyBlackTexture2D = nullptr;
        mDefaultMaterial = nullptr;

        mBoxMesh = nullptr;
    }
} // namespace cube
