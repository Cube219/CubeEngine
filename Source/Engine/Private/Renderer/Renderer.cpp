#include "Renderer.h"

#include "imgui.h"

#include "Checker.h"
#include "Engine.h"
#include "GAPI_CommandList.h"
#include "GAPI_Pipeline.h"
#include "GAPI_SwapChain.h"
#include "MatrixUtility.h"
#include "Platform/FileSystem.h"
#include "Platform/Platform.h"
#include "RenderCore/Material.h"
#include "RenderCore/MeshHelper.h"
#include "RenderCore/RenderGraph.h"
#include "RenderCore/RenderGraphTypes.h"
#include "RenderCore/Texture.h"
#include "RenderView.h"
#include "Scene/Scene.h"
#include "Scene/SceneObject.h"

namespace cube
{
    CUBE_REGISTER_SHADER_PARAMETER_LIST(GlobalShaderParameterList);
    CUBE_REGISTER_SHADER_PARAMETER_LIST(ObjectShaderParameterList);
    CUBE_REGISTER_SHADER_PARAMETER_LIST(SubMeshShaderParameterList);

    Renderer::Renderer()
        : mShaderManager(*this)
        , mTextureManager(*this)
        , mPipelineManager(*this)
        , mMaterialManager(*this, mShaderManager, mPipelineManager)
        , mLightManager(*this)
        , mTonemap(*this)
        , mRenderUtils(*this)
        , mResourceManager(*this)
        , mTextureViewer(*this)
        , mRayTracingDebugView(*this)
    {
    }

    void Renderer::Initialize(gapi::GAPIName gAPIName, const ImGUIContext& imGUIContext, Uint32 numGPUSync)
    {
        CUBE_LOG(Info, Renderer, "Initialize renderer. (GAPI: {})", GAPINameToString(gAPIName));

        mNumGPUSync = numGPUSync;
        mCurrentRenderingFrame = 0;

        // GAPI init
        platform::FilePath dLibPath;
        switch (gAPIName)
        {
        case gapi::GAPIName::DX12:
            dLibPath = platform::FilePath(CUBE_T("CE-GAPI_DX12"));
            break;
        case gapi::GAPIName::Metal:
            dLibPath = platform::FilePath(CUBE_T("CE-GAPI_Metal"));
            break;

        case gapi::GAPIName::Unknown:
        default:
            CHECK_FORMAT(false, "Invalid GAPIName: {}", (int)gAPIName);
            break;
        }

        mGAPI_DLib = platform::Platform::LoadDLib(dLibPath);
        CHECK_FORMAT(mGAPI_DLib, "Cannot load GAPI library! (Name: {})", dLibPath.ToString());

        using CreateGAPIFunction = GAPI* (*)();
        auto createGAPIFunc = reinterpret_cast<CreateGAPIFunction>(mGAPI_DLib->GetFunction(CUBE_T("CreateGAPI")));
        mGAPI = SharedPtr<GAPI>(createGAPIFunc());

        mGAPI->Initialize({
            .numGPUSync = numGPUSync,
            .enableDebugLayer = true,
            .imGUI = imGUIContext
        });

        mBackbufferFormat = gapi::ElementFormat::RGBA8_UNorm;
        mColorFormat = gapi::ElementFormat::RG11B10_Float;
        mDepthStencilFormat = gapi::ElementFormat::D32_Float;

        mUploadManager.Initialize(mGAPI.get());

        mShaderParameterListManager.Initialize(mGAPI.get(), mNumGPUSync);
        mShaderManager.Initialize(false);
        mTextureManager.Initialize(mGAPI.get(), mNumGPUSync);
        mSamplerManager.Initialize(mGAPI.get());
        mPipelineManager.Initialize();
        mMaterialManager.Initialize();
        mLightManager.Initialize();

        mRenderImGUI = (imGUIContext.context != nullptr);

        mCommandList = mGAPI->CreateCommandList({
            .debugName = CUBE_T("MainCommandList")
        });

        mBackbufferWidth = platform::Platform::GetWindowWidth();
        mBackbufferHeight = platform::Platform::GetWindowHeight();
        mSwapChain = mGAPI->CreateSwapChain({
            .width = mBackbufferWidth,
            .height = mBackbufferHeight,
            .vsync = true,
            .backbufferFormat = mBackbufferFormat,
            .backbufferCount = 2,
            .debugName = CUBE_T("MainSwapChain"),
        });

        mTonemap.Initialize();
        mRenderUtils.Initialize();

        mTextureViewer.Initialize(mNumGPUSync);
        mRayTracingDebugView.Initialize(mGAPI->GetInfo().supportsHWRT, mGAPI->GetInfo().supportRayTracingPipeline);

        LoadResources();
    }

    void Renderer::Shutdown(const ImGUIContext& imGUIContext)
    {
        CUBE_LOG(Info, Renderer, "Shutdown renderer.");

        mGAPI->WaitAllGPUSync();

        ClearResources();

        mRenderView = nullptr;

        mRayTracingDebugView.Shutdown();
        mTextureViewer.Shutdown();

        mRenderUtils.Shutdown();
        mTonemap.Shutdown();

        mCurrentBackbuffer = nullptr;
        mSwapChain = nullptr;

        mCommandList = nullptr;

        mLightManager.Shutdown();
        mMaterialManager.Shutdown();
        mPipelineManager.Shutdown();
        mSamplerManager.Shutdown();
        mTextureManager.Shutdown();
        mShaderManager.Shutdown();
        mShaderParameterListManager.Shutdown();

        mUploadManager.Shutdown();

        mGAPI->Shutdown(imGUIContext);
        mGAPI = nullptr;
        mGAPI_DLib = nullptr;
    }

    void Renderer::OnLoopImGUIContent()
    {
        if (ImGui::TreeNodeEx("Lighting", ImGuiTreeNodeFlags_DefaultOpen))
        {
            mLightManager.OnLoopImGUIContent();

            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("PostProcess", ImGuiTreeNodeFlags_DefaultOpen))
        {
            mTonemap.OnLoopImGUIContent();

            ImGui::TreePop();
        }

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

        if (ImGui::TreeNodeEx("Debug", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::SeparatorText("Gizmos");

            ImGui::Checkbox("Show Axis", &mShowAxis);

            ImGui::Checkbox("Wireframe", &mWireframe);

            ImGui::SeparatorText("Texture Viewer");
            if (ImGui::Button("Show"))
            {
                mTextureViewer.Show();
            }

            ImGui::Checkbox("RayTracing Debug View", &mShowRayTracingDebugView);

            ImGui::TreePop();
        }

        mTextureViewer.OnLoopImGUI();
    }

    void Renderer::BeginImGUI()
    {
        mGAPI->BeginImGUI();
    }

    void Renderer::RenderAndPresent()
    {
        mCurrentRenderingFrame++;
        mGAPI->BeginRenderingFrame();
        mShaderParameterListManager.MoveNextFrame();
        mTextureViewer.MoveToNextFrame();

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

        RGBuilder builder(*this);

        mResourceManager.ExecutePreprocessTasks(builder);
        mResourceManager.ExecuteBLASBuilds(builder);
        if (Scene* scene = Engine::GetScene())
        {
            scene->UpdateRenderScene(builder, mCurrentRenderingFrame);
        }

        RenderImpl(builder);
        builder.ExecuteAndSubmit(*mCommandList);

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

    void Renderer::SetRenderView(SharedPtr<RenderView> renderView)
    {
        mRenderView = std::move(renderView);
    }

    SharedPtr<RenderView> Renderer::GetRenderView() const
    {
        return mRenderView;
    }

    float Renderer::GetGPUTimeMS() const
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

    void Renderer::RenderImpl(RGBuilder& builder)
    {
        if (mRenderView == nullptr)
        {
            return;
        }

        {
            RG_GPU_EVENT_SCOPE(builder, CUBE_T("Frame"));

            RGShaderParameterListHandle<GlobalShaderParameterList> globalShaderParameterList = builder.CreateShaderParameterList<GlobalShaderParameterList>();
            builder.BindGlobalShaderParameterList(globalShaderParameterList);

            gapi::Viewport viewport = {
                .x = 0.0f,
                .y = 0.0f,
                .width = static_cast<float>(mRenderView->GetWidth()),
                .height = static_cast<float>(mRenderView->GetHeight()),
            };
            gapi::ScissorRect scissor = {
                .x = 0,
                .y = 0,
                .width = mRenderView->GetWidth(),
                .height = mRenderView->GetHeight(),
            };

            builder.AddPass(CUBE_T("Init global settings"), [viewport, scissor](gapi::CommandList& commandList)
                {
                    gapi::Viewport vp = viewport;
                    gapi::ScissorRect sr = scissor;
                    commandList.SetViewports({ &vp, 1 });
                    commandList.SetScissors({ &sr, 1 });
                    commandList.SetPrimitiveTopology(gapi::PrimitiveTopology::TriangleList);
                });

            mMaterialManager.UpdateMaterialInfoBuffer(builder);
            mMaterialManager.BindMaterialShaderParameterList(builder);

            gapi::TextureInfo colorTextureInfo = {
                .format = mColorFormat,
                .type = gapi::TextureType::Texture2D,
                .flags = gapi::TextureFlag::RenderTarget | gapi::TextureFlag::UAV,
                .width = mRenderView->GetWidth(),
                .height = mRenderView->GetHeight(),
            };
            RGTextureHandle colorTexture = builder.CreateTexture(colorTextureInfo, CUBE_T("ColorTexture"));
            gapi::TextureInfo depthTextureInfo = {
                .format = mDepthStencilFormat,
                .type = gapi::TextureType::Texture2D,
                .flags = gapi::TextureFlag::DepthStencil,
                .width = mRenderView->GetWidth(),
                .height = mRenderView->GetHeight(),
            };
            RGTextureHandle depthStencil = builder.CreateTexture(depthTextureInfo, CUBE_T("DepthStencilTexture"));

            mRenderView->SetViewShaderParameterList(builder);

            if (!RenderDebugView(builder, colorTexture, depthStencil))
            {
                RenderMainPass(builder, colorTexture, depthStencil);
            }

            mMaterialManager.UnbindMaterialShaderParameterList(builder);

            const gapi::TextureInfo tonemappedColorTextureInfo = {
                .format = mColorFormat,
                .type = gapi::TextureType::Texture2D,
                .flags = gapi::TextureFlag::UAV,
                .width = mRenderView->GetWidth(),
                .height = mRenderView->GetHeight(),
            };
            RGTextureHandle tonemappedColor = builder.CreateTexture(tonemappedColorTextureInfo, CUBE_T("Tonemapped Color"));
            mTonemap.Execute(builder, colorTexture, tonemappedColor);

            RGTextureHandle backbuffer = builder.RegisterTexture(mCurrentBackbuffer, gapi::ResourceLayout::Common_Direct, gapi::ResourceLayout::Common_Direct);
            mRenderUtils.CopyTexturePS(builder, tonemappedColor, backbuffer);

            {
                RG_GPU_TIMESTAMP_SCOPE(builder, CUBE_T("Texture Viewer"));

                mTextureViewer.Update(builder);
            }
        }
    }

    void Renderer::ResizeSwapChainIfNeeded()
    {
        if (mRenderView == nullptr)
        {
            return;
        }

        const Uint32 width = mRenderView->GetWidth();
        const Uint32 height = mRenderView->GetHeight();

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

    bool Renderer::RenderDebugView(RGBuilder& builder, RGTextureHandle colorTexture, RGTextureHandle depthStencilTexture)
    {
        Scene* scene = Engine::GetScene();
        if (mShowRayTracingDebugView && scene)
        {
            return mRayTracingDebugView.RenderDebugView(builder, *scene, colorTexture);
        }

        return false;
    }

    void Renderer::RenderMainPass(RGBuilder& builder, RGTextureHandle colorTexture, RGTextureHandle depthStencilTexture)
    {
        gapi::RasterizerState::FillMode fillMode = mWireframe
            ? gapi::RasterizerState::FillMode::Line
            : gapi::RasterizerState::FillMode::Solid;

        RG_GPU_TIMESTAMP_SCOPE(builder, CUBE_T("MainPass"));

        mLightManager.UpdateLightInfoBuffers(builder);
        mLightManager.BindLightShaderParameterList(builder);

        RGTextureRTVHandle colorRTV = builder.CreateRTV(colorTexture);
        RGTextureDSVHandle depthStencilDSV = builder.CreateDSV(depthStencilTexture);

        RGBuilder::RenderPassInfo renderPassInfo;
        renderPassInfo.colors.push_back({
            .color = colorRTV,
            .loadOperation = gapi::LoadOperation::Clear,
            .storeOperation = gapi::StoreOperation::Store,
            .clearColor = { 0.2f, 0.2f, 0.2f, 1.0f }
        });
        renderPassInfo.depthStencil = {
            .dsv = depthStencilDSV,
            .loadOperation = gapi::LoadOperation::Clear,
            .storeOperation = gapi::StoreOperation::Store,
            .clearDepth = 0.0f
        };

        builder.BeginRenderPass(renderPassInfo);

        const gapi::RasterizerState mainPassRasterizerState = {
            .fillMode = fillMode
        };
        const gapi::DepthStencilState mainPassDepthStencilState = {
            .enableDepth = true,
            .depthFunction = gapi::CompareFunction::Greater
        };

        if (Scene* scene = Engine::GetScene())
        {
            FrameVector<RGBuilder::DrawMeshInfo> drawMeshInfos;
            for (const UniquePtr<SceneObject>& sceneObject : scene->GetSceneObjects())
            {
                if (SharedPtr<Mesh> mesh = sceneObject->GetMesh())
                {
                    drawMeshInfos.push_back({
                        .mesh = mesh,
                        .rasterizerState = mainPassRasterizerState,
                        .depthStencilState = mainPassDepthStencilState,
                        .materials = sceneObject->GetMaterials(),
                        .transformMatrix = sceneObject->GetTransformMatrix() * scene->GetSceneTransformMatrix(),
                    });
                }
            }

            builder.AddDrawMeshPass(CUBE_T("Draw Scene"), drawMeshInfos, {});
        }

        if (mShowAxis)
        {
            FrameVector<RGBuilder::DrawMeshInfo> drawAxisMeshInfos;
            WeakPtr<Material> xAxisMaterial = mXAxisMaterial;
            drawAxisMeshInfos.push_back({
                .mesh = mBoxMesh,
                .rasterizerState = mainPassRasterizerState,
                .depthStencilState = mainPassDepthStencilState,
                .materials = { &xAxisMaterial, 1 },
                .transformMatrix = mXAxisTransformMatrix,
            });
            WeakPtr<Material> yAxisMaterial = mYAxisMaterial;
            drawAxisMeshInfos.push_back({
                .mesh = mBoxMesh,
                .rasterizerState = mainPassRasterizerState,
                .depthStencilState = mainPassDepthStencilState,
                .materials = { &yAxisMaterial, 1 },
                .transformMatrix = mYAxisTransformMatrix
            });
            WeakPtr<Material> zAxisMaterial = mZAxisMaterial;
            drawAxisMeshInfos.push_back({
                .mesh = mBoxMesh,
                .rasterizerState = mainPassRasterizerState,
                .depthStencilState = mainPassDepthStencilState,
                .materials = { &zAxisMaterial, 1 },
                .transformMatrix = mZAxisTransformMatrix
            });
            builder.AddDrawMeshPass(CUBE_T("Draw Axis"), drawAxisMeshInfos, {});
        }

        mLightManager.UnbindLightShaderParameterList(builder);

        mLightManager.GetEnvironmentMapping().DrawSkybox(builder);

        builder.EndRenderPass();
    }

    void Renderer::LoadResources()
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

        {
            mXAxisTransformMatrix = MatrixUtility::GetScale(4.0f, 0.2f, 0.2f) + MatrixUtility::GetTranslation_Add(2, 0, 0);
            mXAxisMaterial = Material::Create(CUBE_T("XAxisMaterial"));
            mXAxisMaterial->SetBaseColor({ 1.0f, 0.0f, 0.0f, 1.0f });

            mYAxisTransformMatrix = MatrixUtility::GetScale(0.2f, 4.0f, 0.2f) + MatrixUtility::GetTranslation_Add(0, 2, 0);
            mYAxisMaterial = Material::Create(CUBE_T("YAxisMaterial"));
            mYAxisMaterial->SetBaseColor({ 0.0f, 1.0f, 0.0f, 1.0f });

            mZAxisTransformMatrix = MatrixUtility::GetScale(0.2f, 0.2f, 4.0f) + MatrixUtility::GetTranslation_Add(0, 0, 2);
            mZAxisMaterial = Material::Create(CUBE_T("ZAxisMaterial"));
            mZAxisMaterial->SetBaseColor({ 0.0f, 0.0f, 1.0f, 1.0f });
        }

        mLightManager.LoadResources();
    }

    void Renderer::ClearResources()
    {
        mLightManager.ClearResources();

        mZAxisMaterial = nullptr;
        mYAxisMaterial = nullptr;
        mXAxisMaterial = nullptr;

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
