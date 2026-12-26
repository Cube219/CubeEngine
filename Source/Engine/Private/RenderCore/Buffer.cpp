#include "Buffer.h"

#include "Engine.h"
#include "GAPI.h"
#include "GAPI_Buffer.h"
#include "RenderSystem.h"

namespace cube
{
    BufferResource::BufferResource(const gapi::BufferCreateInfo& createInfo)
    {
        mBuffer = RenderSystem::GetGAPI().CreateBuffer(createInfo);
    }
} // namespace cube
