#pragma once

#include "EngineHeader.h"

#include "RenderCore/Pipeline.h"
#include "RenderCore/RenderGraphTypes.h"

namespace cube
{
    class RGBuilder;
    class Renderer;
    class RenderGraph;
    class Shader;

    class RenderUtils
    {
    public:
        RenderUtils(Renderer& renderer);
        ~RenderUtils() = default;

        void Initialize();
        void Shutdown();

        void CopyTexturePS(RGBuilder& builder, RGTextureHandle src, RGTextureHandle dst);

    private:
        Renderer& mRenderer;

        SharedPtr<Shader> mFullScreenVS;

        SharedPtr<Shader> mCopyTexturePS;
        GraphicsPipelineInfo mCopyTexturePSPipelineInfo;
    };
} // namespace cube
