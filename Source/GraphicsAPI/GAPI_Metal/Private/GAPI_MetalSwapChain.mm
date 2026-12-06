#include "GAPI_MetalSwapChain.h"

#include "Checker.h"
#include "Logger.h"
#include "MetalDevice.h"
#include "MetalTypes.h"
#include "Platform/MacOS/MacOSPlatform.h"
#include "Platform/MacOS/MacOSUtility.h"

namespace cube
{
    namespace gapi
    {
        // MetalBackbufferTexture

        MetalBackbufferTexture::MetalBackbufferTexture(const TextureCreateInfo& createInfo, MetalDevice& device)
            : MetalTexture(createInfo, device, true)
            , mViewReferenceCount(0)
        {
            mFromExisted = true;
            // Backbuffer has a one subresource.
            mSubresourceLayouts.push_back({ 0, 0 });
        }

        MetalBackbufferTexture::~MetalBackbufferTexture()
        {
        }

        void* MetalBackbufferTexture::Map()
        {
            NO_ENTRY_FORMAT("Cannot map backbuffer texture.");
            return nullptr;
        }

        void MetalBackbufferTexture::Unmap()
        {
            NO_ENTRY_FORMAT("Cannot unmap backbuffer texture.");
        }

        SharedPtr<TextureSRV> MetalBackbufferTexture::CreateSRV(const TextureSRVCreateInfo& createInfo)
        {
            NO_ENTRY_FORMAT("Cannot create SRV for backbuffer texture.");
            return nullptr;
        }

        SharedPtr<TextureUAV> MetalBackbufferTexture::CreateUAV(const TextureUAVCreateInfo& createInfo)
        {
            NO_ENTRY_FORMAT("Cannot create UAV for backbuffer texture.");
            return nullptr;
        }

        SharedPtr<TextureRTV> MetalBackbufferTexture::CreateRTV(const TextureRTVCreateInfo& createInfo)
        {
            return std::make_shared<MetalBackbufferRTV>(createInfo, shared_from_this(), mDevice);
        }

        SharedPtr<TextureDSV> MetalBackbufferTexture::CreateDSV(const TextureDSVCreateInfo& createInfo)
        {
            CHECK_FORMAT(false, "Cannot create DSV for backbuffer texture.");
            return nullptr;
        }

        void MetalBackbufferTexture::UpdateDrawableTexture(id<MTLTexture> texture)
        {
            CHECK_FORMAT(mViewReferenceCount == 0, "You must release all related views before update drawable texture.");

            mMTLTexture = texture;
        }

        void MetalBackbufferTexture::UpdateSize(Uint32 width, Uint32 height)
        {
            CHECK_FORMAT(mViewReferenceCount == 0, "You must release all related views before resize the backbuffer texture.");

            mInfo.width = width;
            mInfo.height = height;
        }

        MetalBackbufferRTV::MetalBackbufferRTV(const TextureRTVCreateInfo& createInfo, SharedPtr<MetalTexture> texture, MetalDevice& device)
            : MetalTextureRTV(createInfo, texture, device)
            , mParentBackbufferTexture(dynamic_cast<MetalBackbufferTexture*>(texture.get()))
        {
            CHECK(mParentBackbufferTexture);
            mParentBackbufferTexture->mViewReferenceCount++;
        }

        MetalBackbufferRTV::~MetalBackbufferRTV()
        {
            mParentBackbufferTexture->mViewReferenceCount--;
        }

        // MetalSwapChain

        MetalSwapChain::MetalSwapChain(MetalDevice& device, const SwapChainCreateInfo& createInfo)
            : SwapChain(createInfo)
            , mDevice(device)
            , mWidth(createInfo.width)
            , mHeight(createInfo.height)
            , mPendingResize(false)
        {
            platform::MacOSUtility::DispatchToMainThreadAndWait(
                [this, device = device.GetMTLDevice(),
                 width = createInfo.width, height = createInfo.height, format = createInfo.backbufferFormat]
                {
                CubeWindow* window = platform::MacOSPlatform::GetWindow();
                NSView* contentView = window.contentView;

                mLayer = [[CAMetalLayer alloc] init];
                mLayer.device = device;
                mLayer.pixelFormat = GetMetalElementFormatInfo(format).pixelFormat;
                mLayer.framebufferOnly = NO;
                mLayer.presentsWithTransaction = NO;
                mLayer.drawableSize = NSMakeSize(width, height);
                mLayer.frame = contentView.bounds;

                contentView.layer = mLayer;
                contentView.wantsLayer = YES;
            });

            TextureCreateInfo texCreateInfo = {
                .usage = ResourceUsage::GPUOnly,
                .textureInfo = {
                    .format = createInfo.backbufferFormat,
                    .type = TextureType::Texture2D,
                    .flags = TextureFlag::RenderTarget,
                    .width = createInfo.width,
                    .height = createInfo.height
                },
                .debugName = CUBE_T("Backbuffer")
            };
            mBackbufferTexture = std::make_shared<MetalBackbufferTexture>(texCreateInfo, mDevice);
        }

        MetalSwapChain::~MetalSwapChain()
        {
            platform::MacOSUtility::DispatchToMainThreadAndWait([this] {
                CubeWindow* window = platform::MacOSPlatform::GetWindow();
                if (window != nil)
                {
                    NSView* contentView = window.contentView;
                    if (contentView.layer == mLayer)
                    {
                        contentView.layer = nil;
                        contentView.wantsLayer = NO;
                    }
                }
                mLayer = nil;
            });
        }

        void MetalSwapChain::AcquireNextImage()
        {
            Uint32 numSizeMismatch = 0;
            while (true)
            {
                mCurrentDrawable = [mLayer nextDrawable];

                if (mCurrentDrawable)
                {
                    if (!mPendingResize)
                    {
                        break;
                    }

                    id<MTLTexture> drawableTexture = mCurrentDrawable.texture;
                    if (drawableTexture.width == mWidth && drawableTexture.height == mHeight)
                    {
                        break;
                    }

                    if (numSizeMismatch >= 3)
                    {
                        CUBE_LOG(Warning, Metal,
                            "Failed to acquire the drawable with the target size ({0}x{1}) after {2} retries. "
                            "Use the drawable with the size ({3}x{4}) instead.",
                            mWidth, mHeight, numSizeMismatch, (Uint32)(drawableTexture.width), (Uint32)(drawableTexture.height));
                        break;
                    }

                    numSizeMismatch++;
                }
                else
                {
                    CUBE_LOG(Error, MetalSwapChain, "Failed to get next drawable.");
                }
            }

            mPendingResize = false;

            mBackbufferTexture->UpdateDrawableTexture(mCurrentDrawable.texture);
        }

        void MetalSwapChain::Present()
        {
            id<MTLCommandBuffer> commandBuffer = [mDevice.GetMainCommandQueue() commandBuffer];
            [commandBuffer presentDrawable:mCurrentDrawable];
            [commandBuffer commit];
            mCurrentDrawable = nil;
        }

        void MetalSwapChain::Resize(Uint32 width, Uint32 height)
        {
            mBackbufferTexture->UpdateSize(width, height);
            mWidth = width;
            mHeight = height;
            mPendingResize = true;

            [mLayer setDrawableSize:NSMakeSize(width, height)];
            [mLayer setFrame:NSMakeRect(0, 0, width, height)];
        }

        void MetalSwapChain::SetVsync(bool vsync)
        {
            // TODO: It is possible?
        }
    } // namespace gapi
} // namespace cube
