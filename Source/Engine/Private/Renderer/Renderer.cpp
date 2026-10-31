#include "Renderer.h"

#include "imgui.h"

#include "Checker.h"
#include "Engine.h"
#include "MatrixUtility.h"
#include "RenderCore/RenderGraph.h"
#include "RenderCore/RenderGraphTypes.h"
#include "RenderSystem.h"
#include "RenderView.h"
#include "Scene/Scene.h"
#include "Scene/SceneObject.h"

namespace cube
{
    CUBE_REGISTER_SHADER_PARAMETER_LIST(GlobalShaderParameterList);

    Renderer::Renderer()
        : mLightManager(*this)
    {
    }

    void Renderer::Initialize()
    {
        mColorFormat = gapi::ElementFormat::RG11B10_Float;
        mDepthStencilFormat = gapi::ElementFormat::D32_Float;

        mLightManager.Initialize();

        mTonemap.Initialize();
        mRenderUtils.Initialize();

        mTextureViewer.Initialize(RenderSystem::GetNumGPUSync());
        mRayTracingDebugView.Initialize(RenderSystem::GetGAPI().GetInfo().supportsHWRT, RenderSystem::GetGAPI().GetInfo().supportRayTracingPipeline);

        LoadResources();
    }

    void Renderer::Shutdown()
    {
        // RenderSystem::GetGAPI().WaitAllGPUSync();

        ClearResources();

        mRenderView = nullptr;

        mRayTracingDebugView.Shutdown();
        mTextureViewer.Shutdown();

        mRenderUtils.Shutdown();
        mTonemap.Shutdown();

        mLightManager.Shutdown();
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

    void Renderer::Render(gapi::CommandList& commandList)
    {
        mTextureViewer.MoveToNextFrame();

        RGBuilder builder;

        RenderSystem::GetResourceManager().ExecutePreprocessTasks(builder);
        RenderSystem::GetResourceManager().ExecuteBLASBuilds(builder);
        if (Scene* scene = Engine::GetScene())
        {
            scene->UpdateRenderScene(builder, RenderSystem::GetCurrentRenderingFrame());
        }

        RenderImpl(builder);
        builder.ExecuteAndSubmit(commandList);
    }

    void Renderer::SetRenderView(SharedPtr<RenderView> renderView)
    {
        mRenderView = std::move(renderView);
    }

    SharedPtr<RenderView> Renderer::GetRenderView() const
    {
        return mRenderView;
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

            MaterialManager& materialManager = RenderSystem::GetMaterialManager();
            materialManager.UpdateMaterialInfoBuffer(builder);
            materialManager.BindMaterialShaderParameterList(builder);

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

            materialManager.UnbindMaterialShaderParameterList(builder);

            const gapi::TextureInfo tonemappedColorTextureInfo = {
                .format = mColorFormat,
                .type = gapi::TextureType::Texture2D,
                .flags = gapi::TextureFlag::UAV,
                .width = mRenderView->GetWidth(),
                .height = mRenderView->GetHeight(),
            };
            RGTextureHandle tonemappedColor = builder.CreateTexture(tonemappedColorTextureInfo, CUBE_T("Tonemapped Color"));
            mTonemap.Execute(builder, colorTexture, tonemappedColor);

            RGTextureHandle backbuffer = builder.RegisterTexture(RenderSystem::GetCurrentBackbuffer(), gapi::ResourceLayout::Common_Direct, gapi::ResourceLayout::Common_Direct);
            mRenderUtils.CopyTexturePS(builder, tonemappedColor, backbuffer);

            {
                RG_GPU_TIMESTAMP_SCOPE(builder, CUBE_T("Texture Viewer"));

                mTextureViewer.Update(builder);
            }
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
            SharedPtr<Mesh> boxMesh = RenderSystem::GetBoxMesh();

            FrameVector<RGBuilder::DrawMeshInfo> drawAxisMeshInfos;
            WeakPtr<Material> xAxisMaterial = mXAxisMaterial;
            drawAxisMeshInfos.push_back({
                .mesh = boxMesh,
                .rasterizerState = mainPassRasterizerState,
                .depthStencilState = mainPassDepthStencilState,
                .materials = { &xAxisMaterial, 1 },
                .transformMatrix = mXAxisTransformMatrix,
            });
            WeakPtr<Material> yAxisMaterial = mYAxisMaterial;
            drawAxisMeshInfos.push_back({
                .mesh = boxMesh,
                .rasterizerState = mainPassRasterizerState,
                .depthStencilState = mainPassDepthStencilState,
                .materials = { &yAxisMaterial, 1 },
                .transformMatrix = mYAxisTransformMatrix
            });
            WeakPtr<Material> zAxisMaterial = mZAxisMaterial;
            drawAxisMeshInfos.push_back({
                .mesh = boxMesh,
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
    }
} // namespace cube
