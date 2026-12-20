#pragma once

#include "EngineHeader.h"

#include "GAPI_Pipeline.h"
#include "RenderCore/RenderGraphTypes.h"
#include "RenderCore/RenderTypes.h"
#include "RenderCore/ShaderParameter.h"
#include "Vector.h"

namespace cube
{
    class GraphicsPipeline;
    class MaterialManager;
    class PipelineManager;
    class Renderer;
    class Shader;
    class ShaderManager;
    class TextureResource;
    struct MeshMetadata;

    namespace gapi
    {
        class CommandList;
        class Sampler;
        class Buffer;
        class Texture;
    } // namespace gapi

    // Must match in Material.slang.
    enum class MaterialMode
    {
        Opaque,
        Mask
    };

    // Must match in Material.slang.
    struct MaterialInfo
    {
        Float4 baseColor;
        Float4 diffuseColor;
        Float4 specularColor;

        float shininess;
        Uint32 materialMode;
        float alphaCutoff;
        Uint32 pad0;

        BindlessTexture textureSlot0;
        BindlessTexture textureSlot1;
        BindlessTexture textureSlot2;
        BindlessTexture textureSlot3;
        BindlessTexture textureSlot4;
        Uint32 pad1;
        Uint32 pad2;
    };
    static_assert(sizeof(MaterialInfo) % 16 == 0, "MaterialInfo size must be a multiple of 16 bytes.");

    class MaterialShaderParameterList : public ShaderParameterList
    {
        CUBE_BEGIN_SHADER_PARAMETER_LIST(MaterialShaderParameterList)
            CUBE_SHADER_PARAMETER(RGBufferSRVHandle, materialInfos)
        CUBE_END_SHADER_PARAMETER_LIST
    };

    class Material
    {
    public:
        static SharedPtr<Material> Create(StringView debugName);
        ~Material();

        void SetChannelMappingCode(StringView channelMappingCode);
        void AddAdditionalModule(StringView moduleName);

        void SetBaseColor(Vector4 color);
        void SetDiffuseColor(Vector4 color);
        void SetSpecularColor(Vector4 color);
        void SetShininess(float shininess);
        void SetIsPBR(bool isPBR);

        void SetMode(MaterialMode mode);
        void SetAlphaCutoff(float alphaCutoff);

        void SetTexture(int slotIndex, SharedPtr<TextureResource> texture);

        int GetMaterialSlotIndex() const { return mMaterialSlotIndex; }
        MaterialInfo GenerateMaterialInfo() const;
        void UseResources(RGBuilder& builder, gapi::ResourceSyncFlags syncs) const;
        void MarkUseResources(gapi::CommandList& commandList) const;

        StringView GetDebugName() const { return mDebugName; }

    private:
        friend class MaterialManager;

        Material(StringView debugName);

        Uint64 GetMaterialHash();

        MaterialManager& mMaterialManager;
        int mMaterialSlotIndex = -1;

        bool mIsMaterialHashDirty = true;
        Uint64 mMaterialHash;
        Set<String> mAdditionalModules;
        String mChannelMappingCode;

        bool mIsPBR = true;
        Vector4 mConstantBaseColor;
        Vector4 mConstantDiffuseColor;
        Vector4 mConstantSpecularColor;
        float mConstantShininess = 0.0f;

        MaterialMode mMode = MaterialMode::Opaque;
        float mAlphaCutoff = 0.0f;

        Array<SharedPtr<TextureResource>, 5> mTextures;
        Array<SharedPtr<gapi::TextureSRV>, 5> mTextureSRVs;

        String mDebugName;
    };

    struct MaterialPipelineStateInfo
    {
        gapi::RasterizerState rasterizerState;
        gapi::DepthStencilState depthStencilState;
        Uint32 numRenderTargets = 0;
        Array<gapi::ElementFormat, gapi::MAX_NUM_RENDER_TARGETS> renderTargetFormats;
        gapi::ElementFormat depthStencilFormat = gapi::ElementFormat::Unknown;
    };

    class MaterialManager
    {
    public:
        MaterialManager(Renderer& renderer, ShaderManager& shaderManager, PipelineManager& pipelineManager);
        ~MaterialManager() = default;

        void Initialize();
        void Shutdown();
        
        int RegisterMaterial(const SharedPtr<Material>& material);
        void UpdateMaterialInfo(const Material& material);
        void UnregisterMaterial(const Material& material);

        void UpdateMaterialInfoBuffer(RGBuilder& builder);

        void BindMaterialShaderParameterList(RGBuilder& builder) const;
        void UnbindMaterialShaderParameterList(RGBuilder& builder) const;

        void UseAllMaterialResources(RGBuilder& builder, gapi::ResourceSyncFlags syncs) const;

        SharedPtr<GraphicsPipeline> GetOrCreateMaterialPipeline(
            SharedPtr<Material> material,
            const MaterialPipelineStateInfo& stateInfo
        );

        void ClearMaterialShaderCaches();

    private:
        void ResizeMaterialInfo(Uint32 newNumSlot);

        Renderer& mRenderer;
        ShaderManager& mShaderManager;
        PipelineManager& mPipelineManager;

        struct RegisteredMaterialInfo
        {
            WeakPtr<Material> material;

            void Reset()
            {
                material.reset();
            }
        };
        Vector<RegisteredMaterialInfo> mRegisteredMaterialInfos;
        Vector<int> mFreeMaterialInfoSlotIndices;
        Map<const Material*, int> mRegisteredMaterialLookupMap;

        Vector<int> mDirtyMaterialSlotIndices;
        Uint64 mMaterialInfoBufferSize = 0;
        SharedPtr<gapi::Buffer> mMaterialInfoBuffer;

        HashMap<Uint64, SharedPtr<Shader>> mMaterialVertexShaders;
        HashMap<Uint64, SharedPtr<Shader>> mMaterialPixelShaders;
    };
} // namespace cube
