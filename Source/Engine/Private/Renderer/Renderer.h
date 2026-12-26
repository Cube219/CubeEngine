#pragma once

#include "EngineHeader.h"

#include "DebugView/RayTracingDebugView.h"
#include "GAPI.h"
#include "LightManager.h"
#include "Matrix.h"
#include "RenderCore/Material.h"
#include "RenderUtils.h"
#include "TextureViewer.h"
#include "Tonemap.h"

namespace cube
{
    class Mesh;
    class RenderView;
    class RGBuilder;
    class Scene;

    class GlobalShaderParameterList : public ShaderParameterList
    {
        CUBE_BEGIN_SHADER_PARAMETER_LIST(GlobalShaderParameterList)
        CUBE_END_SHADER_PARAMETER_LIST
    };

    class Renderer
    {
    public:
        Renderer();
        ~Renderer() = default;

        void Initialize();
        void Shutdown();

        void OnLoopImGUIContent();

        void Render(gapi::CommandList& commandList);

        bool IsDrawInWireframe() const { return mWireframe; }

        gapi::ElementFormat GetDepthStencilFormat() const { return mDepthStencilFormat; }

        void SetRenderView(SharedPtr<RenderView> renderView);

        SharedPtr<RenderView> GetRenderView() const;

    private:
        void RenderImpl(RGBuilder& builder);

        bool RenderDebugView(RGBuilder& builder, RGTextureHandle colorTexture, RGTextureHandle depthStencilTexture);
        void RenderMainPass(RGBuilder& builder, RGTextureHandle colorTexture, RGTextureHandle depthStencilTexture);

        void LoadResources();
        void ClearResources();

        LightManager mLightManager;

        Tonemap mTonemap;
        RenderUtils mRenderUtils;

        TextureViewer mTextureViewer;
        RayTracingDebugView mRayTracingDebugView;

        SharedPtr<RenderView> mRenderView;

        gapi::ElementFormat mColorFormat;
        gapi::ElementFormat mDepthStencilFormat;

        bool mShowAxis = true;
        bool mWireframe = false;
        Matrix mXAxisTransformMatrix;
        SharedPtr<Material> mXAxisMaterial;

        Matrix mYAxisTransformMatrix;
        SharedPtr<Material> mYAxisMaterial;

        Matrix mZAxisTransformMatrix;
        SharedPtr<Material> mZAxisMaterial;

        bool mShowRayTracingDebugView = false;
    };
} // namespace cube
