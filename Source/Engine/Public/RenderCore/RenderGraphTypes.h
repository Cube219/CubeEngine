#pragma once

#include "EngineHeader.h"

#include "GAPI_AccelerationStructure.h"
#include "GAPI_Texture.h"
#include "ShaderParameter.h"

namespace cube
{
    class RGBuilder;

    // ===== Resources =====

    class RGResource
    {
    public:
        bool IsTransient() const { return mIsTransient; }

        StringView GetDebugName() const { return mDebugName; }

        virtual void CreateResource(GAPI& gapi) {}
        virtual bool IsResourceCreated() const = 0;
        virtual void UpdateUsePassIndex(int passIndex)
        {
            if (mBeginPass == -1 || mBeginPass > passIndex)
            {
                mBeginPass = passIndex;
            }
            if (mEndPass < passIndex)
            {
                mEndPass = passIndex;
            }
        }

        int GetIndex() const { return mIndex; }

    protected:
        friend class RGBuilder;

        RGResource(int index, StringView debugName);
        virtual ~RGResource() = default;

        bool mIsTransient;

        int mIndex;
        int mBeginPass;
        int mEndPass;

        String mDebugName;
    };

    template <typename RGResourceType>
        requires std::derived_from<RGResourceType, RGResource>
    class RGResourceHandler
    {
    public:
        RGResourceHandler() = default;

        RGResourceType* operator->() const { return mResource; }
        RGResourceType& operator*() const { return *mResource; }

        bool operator==(const RGResourceHandler& rhs) const { return mResource == rhs.mResource; }
        bool operator!=(const RGResourceHandler& rhs) const { return mResource != rhs.mResource; }

        template <typename RGResourceUpcastType>
            requires std::derived_from<RGResourceType, RGResourceUpcastType> && std::derived_from<RGResourceUpcastType, RGResource>
        operator RGResourceHandler<RGResourceUpcastType>() const
        {
            return RGResourceHandler<RGResourceUpcastType>(static_cast<RGResourceUpcastType*>(mResource));
        }

        template <typename RGResourceCastType>
            requires std::derived_from<RGResourceCastType, RGResource>
        RGResourceHandler<RGResourceCastType> Cast() const
        {
            return RGResourceHandler<RGResourceCastType>(dynamic_cast<RGResourceCastType*>(mResource));
        }

        bool IsValid() const { return (mResource != nullptr); }

    private:
        template <typename OtherType>
            requires std::derived_from<OtherType, RGResource>
        friend class RGResourceHandler;

        friend class RGBuilder;

        RGResourceHandler(RGResourceType* resource)
            : mResource(resource)
        {
        }

        RGResourceType* mResource = nullptr;
    };
    using RGResourceHandle = RGResourceHandler<RGResource>;

    // ===== Buffer =====

    enum class RGViewType
    {
        SRV,
        UAV,
        RTV,
        DSV
    };

    class RGBuffer : public RGResource
    {
    public:
        SharedPtr<gapi::Buffer> GetGAPIBuffer() const { return mBuffer; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mBuffer != nullptr; }

        Uint64 CalculateViewHashKey(RGViewType type, gapi::ElementFormat format, Uint64 firstElement, Uint64 numElements) const;

    private:
        friend class RGBuilder;
        friend class RGBufferSRV;
        friend class RGBufferUAV;

        RGBuffer(int index, const gapi::BufferInfo& bufferInfo, StringView debugName);
        RGBuffer(int index, SharedPtr<gapi::Buffer> buffer);
        virtual ~RGBuffer() = default;

        SharedPtr<gapi::Buffer> mBuffer;
        gapi::BufferInfo mBufferInfo;
    };
    using RGBufferHandle = RGResourceHandler<RGBuffer>;

    class RGBufferView : public RGResource
    {
    public:
        Uint64 GetViewHashKey() const
        {
            return mViewHashKey;
        }

    protected:
        friend class RGBuilder;

        RGBufferView(int index, RGBufferHandle rgBuffer, RGViewType type, gapi::ElementFormat format, Uint64 firstElement, Uint64 numElements);
        virtual ~RGBufferView() = default;

        RGBufferHandle mRGBuffer;

        RGViewType mType;
        gapi::ElementFormat mFormat;
        Uint64 mFirstElement;
        Uint64 mNumElements;
        Uint64 mViewHashKey;
    };
    using RGBufferViewHandle = RGResourceHandler<RGBufferView>;

    class RGBufferSRV : public RGBufferView
    {
    public:
        SharedPtr<gapi::BufferSRV> GetSRV() const { return mSRV; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mSRV != nullptr; }

    private:
        friend class RGBuilder;

        RGBufferSRV(int index, RGBufferHandle rgBuffer, const gapi::BufferSRVCreateInfo& createInfo);
        virtual ~RGBufferSRV() = default;

        SharedPtr<gapi::BufferSRV> mSRV;
    };
    using RGBufferSRVHandle = RGResourceHandler<RGBufferSRV>;

    class RGBufferUAV : public RGBufferView
    {
    public:
        SharedPtr<gapi::BufferUAV> GetUAV() const { return mUAV; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mUAV != nullptr; }

    private:
        friend class RGBuilder;

        RGBufferUAV(int index, RGBufferHandle rgBuffer, const gapi::BufferUAVCreateInfo& createInfo);
        virtual ~RGBufferUAV() = default;

        SharedPtr<gapi::BufferUAV> mUAV;
    };
    using RGBufferUAVHandle = RGResourceHandler<RGBufferUAV>;

    // ===== Texture =====

    class RGTexture : public RGResource
    {
    public:
        SharedPtr<gapi::Texture> GetGAPITexture() const { return mTexture; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mTexture != nullptr; }

        const gapi::TextureInfo& GetTextureInfo() const { return mTextureInfo; }

        Uint64 CalculateViewHashKey(RGViewType type, const gapi::SubresourceRange& subresourceRange) const;
        Uint64 CalculateViewHashKey(RGViewType type, const gapi::SubresourceRangeInput& subresourceRangeInput) const;

    protected:
        friend class RGBuilder;
        friend class RGTextureSRV;
        friend class RGTextureUAV;
        friend class RGTextureRTV;
        friend class RGTextureDSV;

        RGTexture(int index, const gapi::TextureInfo& textureInfo, StringView debugName);
        RGTexture(int index, SharedPtr<gapi::Texture> texture);
        virtual ~RGTexture() = default;

        SharedPtr<gapi::Texture> mTexture;
        gapi::TextureInfo mTextureInfo;
    };
    using RGTextureHandle = RGResourceHandler<RGTexture>;

    class RGTextureView : public RGResource
    {
    public:
        virtual void UpdateUsePassIndex(int passIndex) override
        {
            RGResource::UpdateUsePassIndex(passIndex);

            mRGTexture->UpdateUsePassIndex(passIndex);
        }

        const gapi::SubresourceRange GetSubresourceRange() const
        {
            return mSubresourceRange;
        }

        Uint64 GetViewHashKey() const
        {
            return mViewHashKey;
        }

        bool IsOverlap(const RGTextureView& rhs) const
        {
            if (mRGTexture != rhs.mRGTexture)
            {
                return false;
            }
            return mSubresourceRange.IsOverlap(rhs.mSubresourceRange);
        }

        RGTextureHandle GetParent() const { return mRGTexture; }

    protected:
        friend class RGBuilder;

        RGTextureView(int index, RGTextureHandle rgTexture, RGViewType type, const gapi::SubresourceRangeInput& subresourceRange);
        virtual ~RGTextureView() = default;

        RGTextureHandle mRGTexture;
        RGViewType mType;
        gapi::SubresourceRange mSubresourceRange;
        Uint64 mViewHashKey;
    };
    using RGTextureViewHandle = RGResourceHandler<RGTextureView>;

    // TODO: Do not generate SRV/UAV at each frame? Cache them in GAPI level?
    class RGTextureSRV : public RGTextureView
    {
    public:
        SharedPtr<gapi::TextureSRV> GetSRV() const { return mSRV; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mSRV != nullptr; }

    private:
        friend class RGBuilder;

        RGTextureSRV(int index, RGTextureHandle rgTexture, const gapi::TextureSRVCreateInfo& createInfo);
        virtual ~RGTextureSRV() = default;

        gapi::TextureSRVCreateInfo mCreateInfo;
        SharedPtr<gapi::TextureSRV> mSRV;
    };
    using RGTextureSRVHandle = RGResourceHandler<RGTextureSRV>;

    class RGTextureUAV : public RGTextureView
    {
    public:
        SharedPtr<gapi::TextureUAV> GetUAV() const { return mUAV; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mUAV != nullptr; }

    private:
        friend class RGBuilder;

        RGTextureUAV(int index, RGTextureHandle rgTexture, const gapi::TextureUAVCreateInfo& createInfo);
        virtual ~RGTextureUAV() = default;

        gapi::TextureUAVCreateInfo mCreateInfo;
        SharedPtr<gapi::TextureUAV> mUAV;
    };
    using RGTextureUAVHandle = RGResourceHandler<RGTextureUAV>;

    class RGTextureRTV : public RGTextureView
    {
    public:
        SharedPtr<gapi::TextureRTV> GetRTV() const { return mRTV; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mRTV != nullptr; }

    private:
        friend class RGBuilder;

        RGTextureRTV(int index, RGTextureHandle rgTexture, const gapi::TextureRTVCreateInfo& createInfo);
        virtual ~RGTextureRTV() = default;

        gapi::TextureRTVCreateInfo mCreateInfo;
        SharedPtr<gapi::TextureRTV> mRTV;
    };
    using RGTextureRTVHandle = RGResourceHandler<RGTextureRTV>;

    class RGTextureDSV : public RGTextureView
    {
    public:
        SharedPtr<gapi::TextureDSV> GetDSV() const { return mDSV; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mDSV != nullptr; }

    private:
        friend class RGBuilder;

        RGTextureDSV(int index, RGTextureHandle rgTexture, const gapi::TextureDSVCreateInfo& createInfo);
        virtual ~RGTextureDSV() = default;

        gapi::TextureDSVCreateInfo mCreateInfo;
        SharedPtr<gapi::TextureDSV> mDSV;
    };
    using RGTextureDSVHandle = RGResourceHandler<RGTextureDSV>;

    // ===== Shader parameter =====

    class RGShaderParameterListBase : public RGResource
    {
    protected:
        friend class RGBuilder;

        RGShaderParameterListBase(int index, const ShaderParameterListInfo& parameterListInfo, SharedPtr<ShaderParameterList> parameterList);
        virtual ~RGShaderParameterListBase() = default;

        virtual bool IsResourceCreated() const override { return true; }

        const ShaderParameterListInfo& mParameterListInfo;
        SharedPtr<ShaderParameterList> mParameterList;
    };
    using RGShaderParameterListBaseHandle = RGResourceHandler<RGShaderParameterListBase>;

    template <typename ShaderParameterListType>
        requires std::derived_from<ShaderParameterListType, ShaderParameterList>
    class RGShaderParameterList : public RGShaderParameterListBase
    {
    private:
        template <typename OtherType>
            requires std::derived_from<OtherType, RGResource>
        friend class RGResourceHandler;
        friend class RGBuilder;

        RGShaderParameterList(int index, SharedPtr<ShaderParameterListType> parameterList, const ShaderParameterListInfo& parameterListInfo)
            : RGShaderParameterListBase(index, parameterListInfo, parameterList)
            , mCastedPtr(dynamic_cast<ShaderParameterListType*>(mParameterList.get()))
        {}
        virtual ~RGShaderParameterList() = default;

        ShaderParameterListType* mCastedPtr;
    };

    // Specialize resource handler for shader parameter list to remove Get() function.
    template <typename ShaderParameterListType>
        requires std::derived_from<ShaderParameterListType, ShaderParameterList>
    class RGResourceHandler<RGShaderParameterList<ShaderParameterListType>>
    {
    public:
        RGResourceHandler() = default;

        ShaderParameterListType* operator->() const { return mResource->mCastedPtr; }
        ShaderParameterListType& operator*() const { return *mResource->mCastedPtr; }

        bool operator==(const RGResourceHandler& rhs) const { return mResource == rhs.mResource; }
        bool operator!=(const RGResourceHandler& rhs) const { return mResource != rhs.mResource; }

        template <typename RGResourceUpcastType>
            requires std::derived_from<RGShaderParameterList<ShaderParameterListType>, RGResourceUpcastType> && std::derived_from<RGResourceUpcastType, RGResource>
        operator RGResourceHandler<RGResourceUpcastType>() const
        {
            return RGResourceHandler<RGResourceUpcastType>(static_cast<RGResourceUpcastType*>(mResource));
        }

        bool IsValid() const { return (mResource != nullptr); }

    private:
        friend class RGBuilder;
        template <typename OtherType>
            requires std::derived_from<OtherType, RGResource>
        friend class RGResourceHandler;

        RGResourceHandler(RGShaderParameterList<ShaderParameterListType>* resource)
            : mResource(resource)
        {
        }

        RGShaderParameterList<ShaderParameterListType>* mResource = nullptr;
    };

    template <typename ShaderParameterListType>
        requires std::derived_from<ShaderParameterListType, ShaderParameterList>
    using RGShaderParameterListHandle = RGResourceHandler<RGShaderParameterList<ShaderParameterListType>>;

    // ===== ShaderParameterTypeInfo specializations for RG handles =====

    template <>
    struct ShaderParameterCPUTypeInfo<RGBufferSRVHandle>
    {
        static constexpr ShaderParameterCPUType type = ShaderParameterCPUType::RGBufferSRV;
        static constexpr Uint32 size = sizeof(RGBufferSRVHandle);
    };

    template <>
    struct ShaderParameterCPUTypeInfo<RGBufferUAVHandle>
    {
        static constexpr ShaderParameterCPUType type = ShaderParameterCPUType::RGBufferUAV;
        static constexpr Uint32 size = sizeof(RGBufferUAVHandle);
    };

    template <>
    struct ShaderParameterCPUTypeInfo<RGTextureSRVHandle>
    {
        static constexpr ShaderParameterCPUType type = ShaderParameterCPUType::RGTextureSRV;
        static constexpr Uint32 size = sizeof(RGTextureSRVHandle);
    };

    template <>
    struct ShaderParameterCPUTypeInfo<RGTextureUAVHandle>
    {
        static constexpr ShaderParameterCPUType type = ShaderParameterCPUType::RGTextureUAV;
        static constexpr Uint32 size = sizeof(RGTextureUAVHandle);
    };

    // ===== Acceleration structure =====
    class RGTLAS : public RGResource
    {
    public:
        SharedPtr<gapi::TLAS> GetGAPITLAS() const { return mTLAS; }

        virtual void CreateResource(GAPI& gapi) override;
        virtual bool IsResourceCreated() const override { return mTLAS != nullptr; }

    private:
        friend class RGBuilder;

        RGTLAS(int index, SharedPtr<gapi::TLAS> tlas);
        virtual ~RGTLAS() = default;

        SharedPtr<gapi::TLAS> mTLAS;
    };
    using RGTLASHandle = RGResourceHandler<RGTLAS>;
} // namespace cube
