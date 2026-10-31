#pragma once

#include "GAPIHeader.h"

#include "CubeString.h"
#include "GAPI_Shader.h"

namespace cube
{
    namespace gapi
    {
        class Shader;

        constexpr int MAX_NUM_RENDER_TARGETS = 8;

        struct RasterizerState
        {
            enum class FillMode
            {
                Line,
                Solid
            };
            FillMode fillMode = FillMode::Solid;

            enum class CullMode
            {
                None,
                Front,
                Back
            };
            CullMode cullMode = CullMode::Back;

            enum class FrontFace
            {
                Clockwise,
                CounterClockwise
            };
            FrontFace frontFace = FrontFace::CounterClockwise;
        };

        enum class BlendFactor
        {
            Zero,
            One,
            SourceColor,
            InverseSourceColor,
            SourceAlpha,
            InverseSourceAlpha,
            DestinationColor,
            InverseDestinationColor,
            DestinationAlpha,
            InverseDestinationAlpha,
            Constant,
            InverseConstant,
            Source1Color,
            InverseSource1Color,
            Source1Alpha,
            InverseSource1Alpha
        };
        enum class BlendOperator
        {
            Add,
            Subtract,
            ReverseSubtract,
            Min,
            Max
        };

        struct BlendState
        {
            bool enableBlend = false;

            BlendFactor colorSrcBlend = BlendFactor::One;
            BlendFactor colorDstBlend = BlendFactor::Zero;
            BlendOperator colorBlendOp = BlendOperator::Add;

            BlendFactor alphaSrcBlend = BlendFactor::One;
            BlendFactor alphaDstBlend = BlendFactor::Zero;
            BlendOperator alphaBlendOp = BlendOperator::Add;

            ColorMaskFlags colorWriteMask = ColorMaskFlag::RGBA;
        };

        enum class CompareFunction
        {
            Less,
            LessEqual,
            Greater,
            GreaterEqual,
            Equal,
            NotEqual,
            Never,
            Always
        };

        enum class StencilOperator
        {
            Keep,
            Zero,
            Replace,
            Invert,
            IncrementAndClamp,
            DecrementAndClamp,
            IncrementAndWrap,
            DecrementAndWrap
        };

        struct StencilDesc
        {
            CompareFunction function = CompareFunction::Equal;
            StencilOperator failOp = StencilOperator::Zero;
            StencilOperator depthFailOp = StencilOperator::Zero;
            StencilOperator passOp = StencilOperator::Keep;
        };

        struct DepthStencilState
        {
            bool enableDepth = false;
            CompareFunction depthFunction = CompareFunction::Less;

            bool enableStencil = false;
            Uint8 stencilReadMask = 0xff;
            Uint8 stencilWriteMask = 0xff;
            StencilDesc stencilFrontFaceDesc;
            StencilDesc stencilBackFaceDesc;
        };

        enum class PrimitiveTopologyType
        {
            Undefined,
            Point,
            Line,
            Triangle,
            Patch
        };

        struct GraphicsPipelineInfo
        {
            SharedPtr<Shader> vertexShader = nullptr;
            SharedPtr<Shader> pixelShader = nullptr;

            RasterizerState rasterizerState;

            Array<BlendState, MAX_NUM_RENDER_TARGETS> blendStates;

            DepthStencilState depthStencilState;

            PrimitiveTopologyType primitiveTopologyType = PrimitiveTopologyType::Triangle;

            Uint32 numRenderTargets;
            Array<ElementFormat, MAX_NUM_RENDER_TARGETS> renderTargetFormats;
            ElementFormat depthStencilFormat = ElementFormat::Unknown;
        };

        struct GraphicsPipelineCreateInfo
        {
            GraphicsPipelineInfo pipelineInfo;

            StringView debugName;
        };

        class GraphicsPipeline
        {
        public:
            GraphicsPipeline() = default;
            virtual ~GraphicsPipeline() = default;
        };

        struct ComputePipelineInfo
        {
            SharedPtr<Shader> shader;
        };

        struct ComputePipelineCreateInfo
        {
            ComputePipelineInfo pipelineInfo;

            StringView debugName;
        };

        class ComputePipeline
        {
        public:
            ComputePipeline() = default;
            virtual ~ComputePipeline() = default;
        };

        struct RayTracingPipelineInfo
        {
            SharedPtr<Shader> rayGenShader;
            // TODO: Use raw pointer? These shaders are managed by shader table.
            ArrayView<SharedPtr<Shader>> hitGroupShaders;
            ArrayView<SharedPtr<Shader>> missShaders;

            Uint32 maxPayloadSize;
            Uint32 maxAttributeSize;
            Uint32 maxRecursionDepth = 1;
        };

        struct RayTracingPipelineCreateInfo
        {
            RayTracingPipelineInfo pipelineInfo;

            StringView debugName;
        };

        class RayTracingPipeline
        {
        public:
            RayTracingPipeline() = default;
            virtual ~RayTracingPipeline() = default;
        };
    } // namespace gapi
} // namespace cube
