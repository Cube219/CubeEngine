#pragma once

#include "EngineHeader.h"

#include "Platform/FileSystem.h"

namespace cube
{
    struct ResourceCacheKey
    {
        String category;
        Uint64 keyHash;
    };

    enum class ResourceCacheGetResult
    {
        Success,
        NotFound,
        Expired,
        Error,
    };

    class ResourceCacheSystem
    {
    public:
        ResourceCacheSystem() = delete;
        ~ResourceCacheSystem() = delete;

        static void Initialize();
        static void Shutdown();

        static ResourceCacheGetResult Get(const ResourceCacheKey& key, Blob& outData);
        static void Put(const ResourceCacheKey& key, BlobView data);

    private:
        struct CacheMetadata
        {
            Uint64 size;
            Time lastAccessTime;
            Time lastWriteTime;
        };

        static void InitializeCacheMap();
        static void ClearExpiredCache();

        static bool mInitialized;

        static platform::FilePath mResourceCacheDirectoryPath;

        static Map<ResourceCacheKey, CacheMetadata> mCacheMetadataMap;
    };
} // namespace cube
