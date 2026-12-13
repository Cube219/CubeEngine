#include "ResourceCacheSystem.h"

#include "Engine.h"

namespace cube
{
    bool ResourceCacheSystem::mInitialized = false;
    platform::FilePath ResourceCacheSystem::mResourceCacheDirectoryPath;

    void ResourceCacheSystem::Initialize()
    {
        mResourceCacheDirectoryPath = Engine::GetResourcesDirectoryPath() / CUBE_T(".cache");
        if (!platform::FileSystem::IsExist(mResourceCacheDirectoryPath))
        {
            platform::FileSystem::MakeDirectory(mResourceCacheDirectoryPath);
        }

        if (!platform::FileSystem::IsDirectory(mResourceCacheDirectoryPath))
        {
            CUBE_LOG(Error, ResourceCacheSystem, "Failed to create resource cache directory: {0}", mResourceCacheDirectoryPath.ToString());
            return;
        }

        mInitialized = true;

        InitializeCacheMap();
        ClearExpiredCache();
    }

    void ResourceCacheSystem::Shutdown()
    {
        if (mInitialized)
        {
            ClearExpiredCache();
        }

        mInitialized = false;
    }

    ResourceCacheGetResult ResourceCacheSystem::Get(const ResourceCacheKey& key, Blob& outData)
    {
        if (!mInitialized)
        {
            return ResourceCacheGetResult::NotFound;
        }
    }

    void ResourceCacheSystem::Put(const ResourceCacheKey& key, BlobView data)
    {
        if (!mInitialized)
        {
            return;
        }
    }

    void ResourceCacheSystem::InitializeCacheMap()
    {
        for (const String& categoryName : platform::FileSystem::GetList(mResourceCacheDirectoryPath))
        {
            platform::FilePath categoryPath = mResourceCacheDirectoryPath / categoryName;
            if (platform::FileSystem::IsDirectory(categoryPath))
            {
                for (const String& fileName : platform::FileSystem::GetList(categoryPath))
                {
                    
                }
            }
        }
    }

    void ResourceCacheSystem::ClearExpiredCache()
    {
    }
} // namespace cube
