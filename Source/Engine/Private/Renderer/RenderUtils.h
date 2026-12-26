#pragma once

#include "EngineHeader.h"

#include "RenderCore/Pipeline.h"
#include "RenderCore/RenderGraphTypes.h"

namespace cube
{
    class RGBuilder;
    class RenderGraph;
    class Shader;

    class RenderUtils
    {
    public:
        RenderUtils() = default;
        ~RenderUtils() = default;

        void Initialize();
        void Shutdown();

        void CopyTexturePS(RGBuilder& builder, RGTextureHandle src, RGTextureHandle dst);

    private:
        SharedPtr<Shader> mFullScreenVS;

        SharedPtr<Shader> mCopyTexturePS;
        GraphicsPipelineInfo mCopyTexturePSPipelineInfo;
    };
} // namespace cube
