#pragma once

#include "EngineHeader.h"

#include "Platform/FileSystem.h"
#include "DateTime.h"

namespace cube
{
    struct ResourceCacheKey
    {
        String category;
        Uint64 keyHash;

        bool operator==(const ResourceCacheKey& rhs) const
        {
            return keyHash == rhs.keyHash && category == rhs.category;
        }
    };
    struct ResourceCacheKeyHash
    {
        size_t operator()(const ResourceCacheKey& key) const
        {
            return HashCombine(HashBytes(key.category.data(), key.category.size() * sizeof(String::value_type)), key.keyHash);
        }
    };

    enum class ResourceCacheGetResult
    {
        Success,
        NotFound,
        Error,
    };

    struct ResourceCacheMetadata
    {
        DateTime lastAccessTime;
        DateTime lastWriteTime;

        Vector<std::pair<AnsiString, String>> additionalData;
    };

    class ResourceCacheSystem
    {
    public:
        static constexpr const Character* cacheFileExtension = CUBE_T(".cache");
        static constexpr const Character* metadataFileExtension = CUBE_T(".meta");

        ResourceCacheSystem() = delete;
        ~ResourceCacheSystem() = delete;

        static void Initialize();
        static void Shutdown();

        static ResourceCacheGetResult Get(const ResourceCacheKey& key, Blob& outData);
        static void Put(const ResourceCacheKey& key, BlobView data, ConstArrayView<std::pair<AnsiString, String>> additionalMetadata);

    private:
        static void InitializeCacheMap();

        static bool GetCacheMetadata(const ResourceCacheKey& key, ResourceCacheMetadata& outMetadata);
        static bool CreateOrUpdateCacheMetadata(const ResourceCacheKey& key, const ResourceCacheMetadata& metadata);

        static bool mInitialized;

        static platform::FilePath mResourceCacheDirectoryPath;

        static HashMap<ResourceCacheKey, ResourceCacheMetadata, ResourceCacheKeyHash> mCacheMetadataMap;
    };
} // namespace cube
