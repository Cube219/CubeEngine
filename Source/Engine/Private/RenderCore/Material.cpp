#include "Material.h"

#include "Allocator/FrameAllocator.h"
#include "Engine.h"
#include "GAPI_Shader.h"
#include "Mesh.h"
#include "Pipeline.h"
#include "RenderGraph.h"
#include "Renderer/Renderer.h"
#include "Shader.h"
#include "Texture.h"

namespace cube
{
    CUBE_REGISTER_SHADER_PARAMETER_LIST(MaterialShaderParameterList);

    SharedPtr<Material> Material::Create(StringView debugName)
    {
        SharedPtr<Material> material(new Material(debugName));
        Engine::GetRenderer()->GetMaterialManager().RegisterMaterial(material);

        return material;
    }

    Material::Material(StringView debugName)
        : mMaterialManager(Engine::GetRenderer()->GetMaterialManager())
        , mConstantBaseColor(1.0f, 0.0f, 0.80392f) // Magenta
        , mDebugName(std::move(debugName))
    {
        static const Character* defaultChannelMappingCode =
            CUBE_T("input.albedo = materialInfo.baseColor.rgb;\n");

        SetChannelMappingCode(defaultChannelMappingCode);
    }

    Material::~Material()
    {
        mMaterialManager.UnregisterMaterial(*this);
    }

    void Material::SetChannelMappingCode(StringView channelMappingCode)
    {
        mChannelMappingCode = channelMappingCode;

        mIsMaterialHashDirty = true;
    }

    void Material::AddAdditionalModule(StringView moduleName)
    {
        auto res = mAdditionalModules.insert(String{ moduleName.begin(), moduleName.end() });

        if (res.second)
        {
            mIsMaterialHashDirty = true;
        }
    }

    void Material::SetBaseColor(Vector4 color)
    {
        mConstantBaseColor = color;
        
        mMaterialManager.UpdateMaterialInfo(*this);
    }

    void Material::SetDiffuseColor(Vector4 color)
    {
        mConstantDiffuseColor = color;
        
        mMaterialManager.UpdateMaterialInfo(*this);
    }

    void Material::SetSpecularColor(Vector4 color)
    {
        mConstantSpecularColor = color;

        mMaterialManager.UpdateMaterialInfo(*this);
    }

    void Material::SetShininess(float shininess)
    {
        mConstantShininess = shininess;

        mMaterialManager.UpdateMaterialInfo(*this);
    }

    void Material::SetIsPBR(bool isPBR)
    {
        mIsPBR = isPBR;

        mIsMaterialHashDirty = true;
    }

    void Material::SetMode(MaterialMode mode)
    {
        mMode = mode;

        mMaterialManager.UpdateMaterialInfo(*this);
    }

    void Material::SetAlphaCutoff(float alphaCutoff)
    {
        mAlphaCutoff = alphaCutoff;

        mMaterialManager.UpdateMaterialInfo(*this);
    }

    void Material::SetTexture(int slotIndex, SharedPtr<TextureResource> texture)
    {
        CHECK_FORMAT(0 <= slotIndex && slotIndex < 5, "Texture slot out of range! ({0})", slotIndex);

        mTextures[slotIndex] = texture;
        if (texture)
        {
            mTextureSRVs[slotIndex] = texture->GetGAPITexture()->CreateSRV({});
        }
        else
        {
            mTextureSRVs[slotIndex] = nullptr;
        }

        mMaterialManager.UpdateMaterialInfo(*this);
    }

    MaterialInfo Material::GenerateMaterialInfo() const
    {
        MaterialInfo materialInfo = MaterialInfo{
            .baseColor = mConstantBaseColor.GetFloat4(),
            .diffuseColor = mConstantDiffuseColor.GetFloat4(),
            .specularColor = mConstantSpecularColor.GetFloat4(),
            .shininess = mConstantShininess,
            .materialMode = static_cast<Uint32>(mMode),
            .alphaCutoff = mAlphaCutoff,
        };

        BindlessTexture dummyBlackTexture2D = BindlessTexture{ .id = Engine::GetRenderer()->GetDummyBlackTexture2DSRV()->GetBindlessId() };

        materialInfo.textureSlot0 = mTextureSRVs[0].get() ? BindlessTexture{ .id = mTextureSRVs[0]->GetBindlessId() } : dummyBlackTexture2D;
        materialInfo.textureSlot1 = mTextureSRVs[1].get() ? BindlessTexture{ .id = mTextureSRVs[1]->GetBindlessId() } : dummyBlackTexture2D;
        materialInfo.textureSlot2 = mTextureSRVs[2].get() ? BindlessTexture{ .id = mTextureSRVs[2]->GetBindlessId() } : dummyBlackTexture2D;
        materialInfo.textureSlot3 = mTextureSRVs[3].get() ? BindlessTexture{ .id = mTextureSRVs[3]->GetBindlessId() } : dummyBlackTexture2D;
        materialInfo.textureSlot4 = mTextureSRVs[4].get() ? BindlessTexture{ .id = mTextureSRVs[4]->GetBindlessId() } : dummyBlackTexture2D;

        return materialInfo;
    }

    void Material::UseResources(RGBuilder& builder, gapi::ResourceSyncFlags syncs) const
    {
        for (Uint32 i = 0; i < mTextures.size(); ++i)
        {
            const SharedPtr<TextureResource>& texture = mTextures[i];
            const SharedPtr<gapi::TextureSRV>& srv = mTextureSRVs[i];

            if (texture && srv)
            {
                RGTextureHandle rgTexture = builder.RegisterTexture(texture->GetGAPITexture());
                builder.UseResource(rgTexture, gapi::SubresourceRangeInput::Convert(srv->GetSubresourceRange()), gapi::ResourceAccessFlag::SRV, gapi::ResourceLayout::SRV, syncs);
            }
        }
    }

    void Material::MarkUseResources(gapi::CommandList& commandList) const
    {
        for (Uint32 i = 0; i < mTextures.size(); ++i)
        {
            const SharedPtr<TextureResource>& texture = mTextures[i];
            const SharedPtr<gapi::TextureSRV>& srv = mTextureSRVs[i];

            if (texture && srv)
            {
                commandList.UseResource(srv);
            }
        }
    }

    Uint64 Material::GetMaterialHash()
    {
        if (mIsMaterialHashDirty)
        {
            mMaterialHash = std::hash<String>{}(mChannelMappingCode);
            for (const String& moduleName : mAdditionalModules)
            {
                mMaterialHash = HashCombine(mMaterialHash, std::hash<String>{}(moduleName));
            }
            // Mix in isPBR flag so PBR and non-PBR materials get separate shader/pipelines.
            if (!mIsPBR)
            {
                mMaterialHash = HashCombine(mMaterialHash, 1);
            }
        }
        mIsMaterialHashDirty = false;

        return mMaterialHash;
    }

    MaterialManager::MaterialManager(Renderer& renderer, ShaderManager& shaderManager, PipelineManager& pipelineManager)
        : mRenderer(renderer)
        , mShaderManager(shaderManager)
        , mPipelineManager(pipelineManager)
    {
    }

    void MaterialManager::Initialize()
    {
        static constexpr Uint32 initialNumMaterialInfo = 128;

        ResizeMaterialInfo(initialNumMaterialInfo);

        // Buffer will be created in UpdateMaterialInfoBuffer.
        mMaterialInfoBufferSize = 0;
    }

    void MaterialManager::Shutdown()
    {
        CHECK_FORMAT(mFreeMaterialInfoSlotIndices.size() == mRegisteredMaterialInfos.size(), "Not all materials are unregistered.");
        mMaterialInfoBuffer = nullptr;

        ClearMaterialShaderCaches();
    }

    int MaterialManager::RegisterMaterial(const SharedPtr<Material>& material)
    {
        CHECK_FORMAT(mRegisteredMaterialLookupMap.find(material.get()) == mRegisteredMaterialLookupMap.end(), "Material is already registered.");

        if (mFreeMaterialInfoSlotIndices.empty())
        {
            ResizeMaterialInfo(mRegisteredMaterialInfos.size() * 2);
        }

        const int newSlotIndex = mFreeMaterialInfoSlotIndices.back();
        mFreeMaterialInfoSlotIndices.pop_back();

        RegisteredMaterialInfo& newMaterialInfo = mRegisteredMaterialInfos[newSlotIndex];
        newMaterialInfo.material = material;
        mRegisteredMaterialLookupMap[material.get()] = newSlotIndex;

        mDirtyMaterialSlotIndices.push_back(newSlotIndex);

        material->mMaterialSlotIndex = newSlotIndex;

        return newSlotIndex;
    }

    void MaterialManager::UpdateMaterialInfo(const Material& material)
    {
        if (auto it = mRegisteredMaterialLookupMap.find(&material); it != mRegisteredMaterialLookupMap.end())
        {
            const int slotIndex = it->second;
            CHECK(material.GetMaterialSlotIndex() == slotIndex);

            mDirtyMaterialSlotIndices.push_back(slotIndex);
        }
        else
        {
            NO_ENTRY_FORMAT("Material is not registered.");
        }
    }

    void MaterialManager::UnregisterMaterial(const Material& material)
    {
        if (auto it = mRegisteredMaterialLookupMap.find(&material); it != mRegisteredMaterialLookupMap.end())
        {
            const int slotIndex = it->second;
            CHECK(material.GetMaterialSlotIndex() == slotIndex);
            
            mRegisteredMaterialInfos[slotIndex].Reset();
            mRegisteredMaterialLookupMap.erase(it);
            mFreeMaterialInfoSlotIndices.push_back(slotIndex);

            mDirtyMaterialSlotIndices.push_back(slotIndex);
        }
        else
        {
            NO_ENTRY_FORMAT("Material is not registered.");
        }
    }

    void MaterialManager::UpdateMaterialInfoBuffer(RGBuilder& builder)
    {
        RGBufferHandle rgMaterialInfoBuffer = mMaterialInfoBuffer ? builder.RegisterBuffer(mMaterialInfoBuffer) : RGBufferHandle();

        if (mMaterialInfoBufferSize != sizeof(MaterialInfo) * mRegisteredMaterialInfos.size())
        {
            if (mMaterialInfoBuffer)
            {
                CUBE_LOG(Info, Material, "Material info buffer size changed ({0} -> {1}).", mMaterialInfoBufferSize, sizeof(MaterialInfo) * mRegisteredMaterialInfos.size());
            }

            SharedPtr<gapi::Buffer> newMaterialInfoBuffer = mRenderer.GetGAPI().CreateBuffer(gapi::BufferCreateInfo{
                .usage = gapi::ResourceUsage::GPUOnly,
                .bufferInfo = gapi::BufferInfo{
                    .type = gapi::BufferType::Structured,
                    .size = sizeof(MaterialInfo) * mRegisteredMaterialInfos.size(),
                    .stride = sizeof(MaterialInfo),
                    .flags = gapi::BufferFlag::None,
                },
                .debugName = CUBE_T("MaterialInfoBuffer")
            });

            RGBufferHandle newRGMaterialInfoBuffer = builder.RegisterBuffer(newMaterialInfoBuffer);
            if (mMaterialInfoBuffer)
            {
                builder.AddPass(CUBE_T("Resize MaterialInfo"),
                    [rgMaterialInfoBuffer, newRGMaterialInfoBuffer, oldBufferSize = mMaterialInfoBufferSize](gapi::CommandList& commandList) mutable
                    {
                        commandList.CopyBuffer(rgMaterialInfoBuffer->GetGAPIBuffer(), 0, newRGMaterialInfoBuffer->GetGAPIBuffer(), 0, oldBufferSize);
                    },
                    [rgMaterialInfoBuffer, newRGMaterialInfoBuffer](RGBuilder& builder)
                    {
                        builder.UseResource(rgMaterialInfoBuffer, gapi::ResourceAccessFlag::CopySrc, gapi::ResourceSyncFlag::Copy);
                        builder.UseResource(newRGMaterialInfoBuffer, gapi::ResourceAccessFlag::CopyDst, gapi::ResourceSyncFlag::Copy);
                    }
                );
            }

            mMaterialInfoBuffer = newMaterialInfoBuffer;
            rgMaterialInfoBuffer = newRGMaterialInfoBuffer;
            mMaterialInfoBufferSize = sizeof(MaterialInfo) * mRegisteredMaterialInfos.size();
        }

        UploadManager& uploadManager = mRenderer.GetUploadManager();
        RemoveDuplicates(mDirtyMaterialSlotIndices);

        FrameVector<UploadDesc> uploadDescs;
        uploadDescs.reserve(mDirtyMaterialSlotIndices.size());
        for (int dirtySlotIndex : mDirtyMaterialSlotIndices)
        {
            UploadDesc uploadDesc = uploadManager.Allocate(mMaterialInfoBuffer, { .offset = dirtySlotIndex * sizeof(MaterialInfo), .size = sizeof(MaterialInfo) });

            const RegisteredMaterialInfo& registeredMaterialInfo = mRegisteredMaterialInfos[dirtySlotIndex];
            const SharedPtr<Material> material = registeredMaterialInfo.material.lock();
            MaterialInfo materialInfo = material ? material->GenerateMaterialInfo() : MaterialInfo();
            memcpy(uploadDesc.pData, &materialInfo, sizeof(MaterialInfo));

            uploadDescs.push_back(uploadDesc);
        }
        if (!uploadDescs.empty())
        {
            builder.AddPass(CUBE_T("Upload MaterialInfo"),
                [&uploadManager, uploadDescs = std::move(uploadDescs)](gapi::CommandList& commandList) mutable
                {
                    for (UploadDesc& uploadDesc : uploadDescs)
                    {
                        uploadManager.Submit(uploadDesc, &commandList);
                    }
                },
                [rgMaterialInfoBuffer](RGBuilder& builder)
                {
                    builder.UseResource(rgMaterialInfoBuffer, gapi::ResourceAccessFlag::CopyDst, gapi::ResourceSyncFlag::Copy);
                }
            );
        }
        mDirtyMaterialSlotIndices.clear();
    }

    void MaterialManager::BindMaterialShaderParameterList(RGBuilder& builder) const
    {
        RGBufferHandle materialInfoBuffer = builder.RegisterBuffer(mMaterialInfoBuffer);
        RGBufferSRVHandle materialInfoBufferSRV = builder.CreateSRV(materialInfoBuffer);

        auto materialShaderParameterList = builder.CreateShaderParameterList<MaterialShaderParameterList>();
        materialShaderParameterList->materialInfos = materialInfoBufferSRV;
        builder.BindGlobalShaderParameterList(materialShaderParameterList);
    }

    void MaterialManager::UnbindMaterialShaderParameterList(RGBuilder& builder) const
    {
        builder.UnbindGlobalShaderParameterList<MaterialShaderParameterList>();
    }

    void MaterialManager::UseAllMaterialResources(RGBuilder& builder, gapi::ResourceSyncFlags syncs) const
    {
        for (auto& [_, slotIndex] : mRegisteredMaterialLookupMap)
        {
            const RegisteredMaterialInfo& registeredMaterialInfo = mRegisteredMaterialInfos[slotIndex];
            if (SharedPtr<Material> material = registeredMaterialInfo.material.lock())
            {
                material->UseResources(builder, syncs);
            }
        }
    }

    SharedPtr<GraphicsPipeline> MaterialManager::GetOrCreateMaterialPipeline(SharedPtr<Material> material, const MaterialPipelineStateInfo& stateInfo)
    {
        const Uint64 shaderHash = material->GetMaterialHash();

        gapi::PreprocessorDefine pbrDefine = { "MATERIAL_PBR", "1" };
        ArrayView<gapi::PreprocessorDefine> shaderDefines;
        if (material->mIsPBR)
        {
            shaderDefines = { &pbrDefine, 1 };
        }

        SharedPtr<Shader>& vertexShader = mMaterialVertexShaders[shaderHash];
        if (!vertexShader)
        {
            platform::FilePath vertexShaderFilePath = Engine::GetShaderDirectoryPath() / CUBE_T("Main.slang");
            vertexShader = mShaderManager.CreateShader({
                .shaderInfo = {
                    .type = gapi::ShaderType::Vertex,
                    .language = gapi::ShaderLanguage::Slang,
                    .entryPoint = "VSMain",
                    .defines = { shaderDefines.begin(), shaderDefines.end() }
                },
                .filePaths = { &vertexShaderFilePath, 1 },
                .debugName = Format<FrameString>(CUBE_T("MaterialVS ({0})"), material->GetDebugName())
            });
        }
        SharedPtr<Shader>& pixelShader = mMaterialPixelShaders[shaderHash];
        if (!pixelShader)
        {
            FrameString getMaterialShaderCode = Format<FrameString>(
                CUBE_T("MaterialInput GetMaterialInput(MaterialInfo materialInfo, PSInput psInput)\n")
                CUBE_T("{{\n")
                CUBE_T("    MaterialInput input = {{}};\n")
                CUBE_T("\n")
                CUBE_T("    {0}")
                CUBE_T("\n")
                CUBE_T("    return input;\n")
                CUBE_T("}}\n"),
                material->mChannelMappingCode
            );

            FrameString additionalImports;
            for (const String& additionalModule : material->mAdditionalModules)
            {
                additionalImports.append(Format<FrameString>(CUBE_T("\nimport {0};"), additionalModule));
            }

            FrameString materialShaderCode = Format<FrameString>(
                CUBE_T("import MainInterface;\n")
                CUBE_T("import Material;\n")
                CUBE_T("{0}\n")
                CUBE_T("\n")
                CUBE_T("export struct MaterialCode : IMaterialCode\n")
                CUBE_T("{{\n")
                CUBE_T("\n")
                CUBE_T("{1}\n")
                CUBE_T("\n")
                CUBE_T("}}\n"),

                additionalImports,
                getMaterialShaderCode
            );

            // Currently dynamic linkage is used in pixel shader only
            platform::FilePath pixelShaderFilePath = Engine::GetShaderDirectoryPath() / CUBE_T("Main.slang");

            pixelShader = mShaderManager.CreateShader({
                .shaderInfo = {
                    .type = gapi::ShaderType::Pixel,
                    .language = gapi::ShaderLanguage::Slang,
                    .entryPoint = "PSMain",
                    .defines = { shaderDefines.begin(), shaderDefines.end() }
                },
                .filePaths = { &pixelShaderFilePath, 1 },
                .materialShaderCode = materialShaderCode,
                .debugName = Format<FrameString>(CUBE_T("MaterialPS ({0})"), material->GetDebugName())
            });
        }

        GraphicsPipelineInfo pipelineInfo = {
            .vertexShader = vertexShader,
            .pixelShader = pixelShader,
            .rasterizerState = stateInfo.rasterizerState,
            .depthStencilState = stateInfo.depthStencilState,
            .numRenderTargets = stateInfo.numRenderTargets,
            .renderTargetFormats = stateInfo.renderTargetFormats,
            .depthStencilFormat = stateInfo.depthStencilFormat
        };
        return mPipelineManager.GetOrCreateGraphicsPipeline({
            .pipelineInfo = pipelineInfo,
            .debugName = Format<FrameString>(CUBE_T("MaterialPipeline ({0})"), material->GetDebugName())
        });
    }

    void MaterialManager::ClearMaterialShaderCaches()
    {
        mMaterialPixelShaders.clear();
        mMaterialVertexShaders.clear();
    }

    void MaterialManager::ResizeMaterialInfo(Uint32 newNumSlot)
    {
        CHECK_FORMAT(mRegisteredMaterialInfos.size() <= newNumSlot, "Only growing is allowed.");

        Uint32 oldNumSlot = static_cast<Uint32>(mRegisteredMaterialInfos.size());

        mRegisteredMaterialInfos.resize(newNumSlot);

        Vector<int> newFreeMaterialInfoSlotIndices;
        for (Uint32 slot = oldNumSlot; slot < newNumSlot; ++slot)
        {
            newFreeMaterialInfoSlotIndices.push_back(static_cast<int>(slot));
        }
        std::reverse(newFreeMaterialInfoSlotIndices.begin(), newFreeMaterialInfoSlotIndices.end());
        newFreeMaterialInfoSlotIndices.insert(newFreeMaterialInfoSlotIndices.end(), mFreeMaterialInfoSlotIndices.begin(), mFreeMaterialInfoSlotIndices.end());

        mFreeMaterialInfoSlotIndices = std::move(newFreeMaterialInfoSlotIndices);
    }
} // namespace cube
