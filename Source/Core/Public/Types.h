#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <map>
#include <span>
#include <stdint.h>
#include <unordered_map>
#include <vector>

// After Visual Studio 15.8, to use extended alignment, you should define it.
// This will occur when you make shared_ptr with the type of alignment over alignof(max_align_t) using std::make_shared
// (https://developercommunity.visualstudio.com/content/problem/274945/stdmake-shared-is-not-honouring-alignment-of-a.html)
#define _ENABLE_EXTENDED_ALIGNED_STORAGE 1
#include <memory>
#include <queue>
#include <set>

namespace cube
{    
    using Int8 = int8_t;
    using Int16 = int16_t;
    using Int32 = int32_t;
    using Int64 = int64_t;

    using Uint8 = uint8_t;
    static constexpr Uint8 Uint8Invalid = (Uint8)(-1);
    using Uint16 = uint16_t;
    static constexpr Uint16 Uint16Invalid = (Uint16)(-1);
    using Uint32 = uint32_t;
    static constexpr Uint32 Uint32Invalid = (Uint32)(-1);
    using Uint64 = uint64_t;
    static constexpr Uint64 Uint64Invalid = (Uint64)(-1);

    using Byte = char;

    using SizeType = size_t;

    constexpr float FLOAT_EPS = std::numeric_limits<float>::epsilon();
    constexpr double DOUBLE_EPS = std::numeric_limits<double>::epsilon();

    template <typename T>
    using SharedPtr = std::shared_ptr<T>;

    template <typename T>
    using UniquePtr = std::unique_ptr<T>;

    template <typename T>
    using WeakPtr = std::weak_ptr<T>;

    template <typename T>
    using Vector = std::vector<T>;

    template <typename Type, size_t Size>
    using Array = std::array<Type, Size>;

    template <typename Type, size_t Extent = std::dynamic_extent>
    using ArrayView = std::span<Type, Extent>;

    template <typename Type, size_t Extent = std::dynamic_extent>
    using ConstArrayView = std::span<const Type, Extent>;

    template <typename T>
    using PriorityQueue = std::priority_queue<T>;
    template <typename T>
    using MinPriorityQueue = std::priority_queue<T, std::vector<T>, std::greater<T>>;

    template <typename Value>
    using Set = std::set<Value>;

    template <typename Key, typename Value>
    using Map = std::map<Key, Value>;

    template <typename Key, typename Value>
    using MultiMap = std::multimap<Key, Value>;

    template <typename Key, typename Value>
    using HashMap = std::unordered_map<Key, Value>;

    // Currently just copy OS-specific time data because it is used for comparison only.
    // Modify it if detail time data is needed.
    using Time = Uint64;

    template <typename T>
    inline void RemoveDuplicates(Vector<T>& vec)
    {
        std::sort(vec.begin(), vec.end());
        vec.erase(std::unique(vec.begin(), vec.end()), vec.end());
    }

    // MurmurHash3
    inline Uint64 HashMix(Uint64 v)
    {
        v ^= v >> 33;
        v *= 0xff51afd7ed558ccdLLU;
        v ^= v >> 33;
        v *= 0xc4ceb9fe1a85ec53LLU;
        v ^= v >> 33;

        return v;
    }

    inline Uint64 HashCombine(Uint64 a)
    {
        return a;
    }

    inline Uint64 HashCombine(Uint64 a, Uint64 b)
    {
        return HashMix(a ^ (b + 0x9e3779b9 + (a << 6) + (a >> 2)));
    }

    template <typename... T>
    inline Uint64 HashCombine(Uint64 lhs, T... values)
    {
        return HashCombine(lhs, HashCombine(values...));
    }

    // FNV-1a 64-bit. Used for hashing arbitrary byte buffers (shader binaries, struct bytes, etc.).
    inline Uint64 HashBytes(const void* data, Uint64 size)
    {
        Uint64 h = 0xcbf29ce484222325ULL;
        const Uint8* p = static_cast<const Uint8*>(data);
        for (Uint64 i = 0; i < size; ++i)
        {
            h ^= p[i];
            h *= 0x100000001b3ULL;
        }
        return h;
    }
} // namespace cube
