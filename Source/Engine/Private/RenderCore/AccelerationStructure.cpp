#include "AccelerationStructure.h"

#include "RenderSystem.h"

namespace cube
{
    SharedPtr<BLASResource> BLASResource::Create(const gapi::BLASCreateInfo& createInfo)
    {
        return std::make_shared<BLASResource>(createInfo);
    }

    BLASResource::BLASResource(const gapi::BLASCreateInfo& createInfo)
        : mVertexBufferToBuild(createInfo.vertexBuffer)
        , mIndexBufferToBuild(createInfo.indexBuffer)
    {
        mGAPIBLAS = RenderSystem::GetGAPI().CreateBLAS(createInfo);
    }
} // namespace cube
