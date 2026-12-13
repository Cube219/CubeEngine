#include "ResourceCacheSystem.h"

#include "Engine.h"
#include "Platform/Platform.h"
#include "StringUtils.h"
#include "TOML.h"

namespace cube
{
    bool ResourceCacheSystem::mInitialized = false;

    platform::FilePath ResourceCacheSystem::mResourceCacheDirectoryPath;

    HashMap<ResourceCacheKey, ResourceCacheMetadata, ResourceCacheKeyHash> ResourceCacheSystem::mCacheMetadataMap;

    void ResourceCacheSystem::Initialize()
    {
        mResourceCacheDirectoryPath = Engine::GetResourcesDirectoryPath() / CUBE_T(".cache");
        if (!platform::FileSystem::IsExist(mResourceCacheDirectoryPath))
        {
            platform::FileSystem::MakeDirectory(mResourceCacheDirectoryPath);
        }

        if (!platform::FileSystem::IsDirectory(mResourceCacheDirectoryPath))
        {
            CUBE_LOG(Error, ResourceCache, "Failed to create resource cache directory: {0}", mResourceCacheDirectoryPath.ToString());
            return;
        }

        InitializeCacheMap();

        mInitialized = true;
    }

    void ResourceCacheSystem::Shutdown()
    {
        mCacheMetadataMap.clear();

        mInitialized = false;
    }

    ResourceCacheGetResult ResourceCacheSystem::Get(const ResourceCacheKey& key, Blob& outData)
    {
        if (!mInitialized)
        {
            return ResourceCacheGetResult::NotFound;
        }

        auto metadataIt = mCacheMetadataMap.find(key);
        if (metadataIt == mCacheMetadataMap.end())
        {
            return ResourceCacheGetResult::NotFound;
        }
        ResourceCacheMetadata& metadata = metadataIt->second;

        FrameAllocationScope scope;

        FrameString cacheFileName = Format<FrameString>(CUBE_T("{0}.{1}"), key.keyHash, cacheFileExtension);
        platform::FilePath cacheFilePath = mResourceCacheDirectoryPath / key.category / cacheFileName;
        if (!platform::FileSystem::IsExist(cacheFilePath) || !platform::FileSystem::IsFile(cacheFilePath))
        {
            CUBE_LOG(Warning, ResourceCache, "Cache metadata file was found, but the cache file is missing. Treat it as not found. (Category: {0} / KeyHash: {1})",
                key.category, key.keyHash);
            return ResourceCacheGetResult::NotFound;
        }

        {
            SharedPtr<platform::File> cacheFile = platform::FileSystem::OpenFile(cacheFilePath, platform::FileAccessModeFlag::Read);
            if (!cacheFile)
            {
                CUBE_LOG(Warning, ResourceCache, "Failed to open the cache file. Treat it as not found. (Category: {0} / KeyHash: {1})",
                    key.category, key.keyHash);
                return ResourceCacheGetResult::NotFound;
            }

            Uint64 fileSize = cacheFile->GetFileSize();
            outData = Blob(fileSize);
            cacheFile->Read(outData.GetData(), fileSize);
        }

        metadata.lastAccessTime = platform::Platform::GetCurrentTime();
        // Ignore errors from updating the metadata.
        CreateOrUpdateCacheMetadata(key, metadata);

        return ResourceCacheGetResult::Success;
    }

    void ResourceCacheSystem::Put(const ResourceCacheKey& key, BlobView data, ConstArrayView<std::pair<AnsiString, String>> additionalMetadata)
    {
        if (!mInitialized)
        {
            return;
        }

        platform::FilePath categoryPath = mResourceCacheDirectoryPath / key.category;
        if (!platform::FileSystem::IsExist(categoryPath))
        {
            platform::FileSystem::MakeDirectory(categoryPath);
        }

        platform::FilePath cacheFilePath = mResourceCacheDirectoryPath / key.category / Format<FrameString>(CUBE_T("{0}.{1}"), key.keyHash, cacheFileExtension);

        {
            // Keep the cache file until the metadata is updated.
            SharedPtr<platform::File> cacheFile = platform::FileSystem::OpenFile(cacheFilePath, platform::FileAccessModeFlag::Write, true);
            if (!cacheFile)
            {
                CUBE_LOG(Error, ResourceCache, "Failed to create cache file. (Category: {0} / KeyHash: {1})",
                    key.category, key.keyHash);

                return;
            }
            cacheFile->Write(data.GetData(), data.GetSize(), true);

            ResourceCacheMetadata& metadata = mCacheMetadataMap[key];
            DateTime nowDateTime = platform::Platform::GetCurrentTime();
            metadata.lastAccessTime = nowDateTime;
            metadata.lastWriteTime = nowDateTime;
            metadata.additionalData = { additionalMetadata.begin(), additionalMetadata.end() };

            if (!CreateOrUpdateCacheMetadata(key, metadata))
            {
                CUBE_LOG(Error, ResourceCache, "Failed to create or update cache metadata. (Category: {0} / KeyHash: {1})",
                    key.category, key.keyHash);
            }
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
                    platform::FilePath filePath = categoryPath / fileName;
                    if (filePath.GetExtension() == metadataFileExtension)
                    {
                        std::optional<Uint64> keyHash = StringUtils::ToInteger<Uint64>(filePath.GetStem());
                        if (!keyHash.has_value())
                        {
                            continue;
                        }

                        ResourceCacheKey key = {
                            .category = categoryName,
                            .keyHash = keyHash.value(),
                        };
                        ResourceCacheMetadata metadata;
                        if (GetCacheMetadata(key, metadata))
                        {
                            mCacheMetadataMap[key] = metadata;
                        }
                    }
                }
            }
        }
    }

    bool ResourceCacheSystem::GetCacheMetadata(const ResourceCacheKey& key, ResourceCacheMetadata& outMetadata)
    {
        platform::FilePath metadataFilePath = mResourceCacheDirectoryPath / key.category / Format<FrameString>(CUBE_T("{0}.{1}"), key.keyHash, metadataFileExtension);

        if (!platform::FileSystem::IsExist(metadataFilePath) || !platform::FileSystem::IsFile(metadataFilePath))
        {
            return false;
        }

        SharedPtr<platform::File> metadataFile = platform::FileSystem::OpenFile(metadataFilePath, platform::FileAccessModeFlag::Read);
        if (!metadataFile)
        {
            return false;
        }
        const Uint64 metadataFileSize = metadataFile->GetFileSize();

        FrameU8String metadataString;
        metadataString.resize(metadataFileSize);
        metadataFile->Read(metadataString.data(), metadataFileSize);

        TOML toml(metadataString);

        auto lastAccessTimeStr = toml.GetString("Metadata", "lastAccessTime");
        if (lastAccessTimeStr.has_value())
        {
            outMetadata.lastAccessTime = DateTime(lastAccessTimeStr.value());
        }
        auto lastWriteTimeStr = toml.GetString("Metadata", "lastWriteTime");
        if (lastWriteTimeStr.has_value())
        {
            outMetadata.lastWriteTime = DateTime(lastWriteTimeStr.value());
        }
        toml.IterateInSection("AdditionalMetadata", [&outMetadata](AnsiStringView key, StringView value)
        {
            outMetadata.additionalData.push_back({ { key.begin(), key.end() }, { value.begin(), value.end() } });
        });

        return true;
    }

    bool ResourceCacheSystem::CreateOrUpdateCacheMetadata(const ResourceCacheKey& key, const ResourceCacheMetadata& metadata)
    {
        platform::FilePath metadataFilePath = mResourceCacheDirectoryPath / key.category / Format<FrameString>(CUBE_T("{0}.{1}"), key.keyHash, metadataFileExtension);

        SharedPtr<platform::File> metadataFile = platform::FileSystem::OpenFile(metadataFilePath, platform::FileAccessModeFlag::Write, true);
        if (!metadataFile)
        {
            return false;
        }

        TOML toml;
        toml.SetString("Metadata", "lastAccessTime", metadata.lastAccessTime.ToString<FrameString>());
        toml.SetString("Metadata", "lastWriteTime", metadata.lastWriteTime.ToString<FrameString>());
        for (const auto& [additionalKey, additionalValue] : metadata.additionalData)
        {
            toml.SetString("AdditionalMetadata", additionalKey, additionalValue);
        }

        U8String metadataStr = toml.Serialize();
        metadataFile->Write(metadataStr.data(), metadataStr.size(), true);

        return true;
    }
} // namespace cube
