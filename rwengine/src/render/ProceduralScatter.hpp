#ifndef _RWENGINE_PROCEDURALSCATTER_HPP_
#define _RWENGINE_PROCEDURALSCATTER_HPP_

// AI-realism v1: deterministic procedural generation that streams around
// the player as they play. Pure logic (no GL, no game assets) so it is
// unit-testable anywhere. The renderer/game layer maps each descriptor
// to an existing model/prop from the player's own legitimate game data;
// nothing here contains or distributes copyrighted assets.
//
// Design: the world is divided into square chunks. Each chunk's content
// is a pure function of (chunkX, chunkY, seed, zone), so revisiting a
// place regenerates the identical scatter -- no storage, no pop-in
// differences between visits, and generation cost is bounded by the
// streaming radius regardless of world size.

#include <cmath>
#include <cstdint>
#include <vector>

namespace procedural {

enum class ScatterKind : uint8_t {
    Vegetation,   // grass tufts, bushes, small trees
    Prop,         // crates, cones, litter, street furniture
    LightGlow,    // extra practical-light glow points at night
    WeatherFx,    // rain splash / dust / leaf drift emitters
};

enum class ZoneKind : uint8_t {
    Urban,
    Suburban,
    Rural,
    Waterfront,
};

struct ScatterItem {
    ScatterKind kind;
    float x, y, z;      // world position (z = height offset hint)
    float scale;        // 0.6 .. 1.6
    float rotation;     // radians
    uint32_t variant;   // model variant index for the game layer
};

struct ScatterConfig {
    float chunkSize = 64.0f;     // metres per chunk
    int radiusChunks = 3;        // streaming radius around the player
    uint32_t seed = 0xB1AC57A2u;
    float density = 1.0f;        // global multiplier (perf scaling)
};

namespace detail {
// splitmix64: small, stable across platforms/compilers.
inline uint64_t hash64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
inline float unit(uint64_t h) {  // [0,1)
    return static_cast<float>(h >> 40) / static_cast<float>(1u << 24);
}
inline int densityFor(ZoneKind zone, ScatterKind kind) {
    // Items per chunk at density 1.0.
    switch (zone) {
        case ZoneKind::Urban:
            return kind == ScatterKind::Prop ? 14
                 : kind == ScatterKind::LightGlow ? 8
                 : kind == ScatterKind::WeatherFx ? 10 : 4;
        case ZoneKind::Suburban:
            return kind == ScatterKind::Vegetation ? 22
                 : kind == ScatterKind::Prop ? 6
                 : kind == ScatterKind::LightGlow ? 5 : 8;
        case ZoneKind::Rural:
            return kind == ScatterKind::Vegetation ? 40
                 : kind == ScatterKind::Prop ? 2
                 : kind == ScatterKind::LightGlow ? 1 : 12;
        case ZoneKind::Waterfront:
            return kind == ScatterKind::Vegetation ? 10
                 : kind == ScatterKind::Prop ? 8
                 : kind == ScatterKind::LightGlow ? 6 : 14;
    }
    return 0;
}
}  // namespace detail

// Generate one chunk. Deterministic: same inputs -> identical output.
inline std::vector<ScatterItem> generateChunk(int chunkX, int chunkY,
                                              ZoneKind zone,
                                              const ScatterConfig& cfg) {
    std::vector<ScatterItem> items;
    const ScatterKind kinds[] = {ScatterKind::Vegetation, ScatterKind::Prop,
                                 ScatterKind::LightGlow,
                                 ScatterKind::WeatherFx};
    for (ScatterKind kind : kinds) {
        int count = static_cast<int>(
            detail::densityFor(zone, kind) * cfg.density + 0.5f);
        for (int i = 0; i < count; ++i) {
            uint64_t h = detail::hash64(
                cfg.seed ^ (static_cast<uint64_t>(
                                static_cast<uint32_t>(chunkX)) << 32) ^
                static_cast<uint32_t>(chunkY) ^
                (static_cast<uint64_t>(static_cast<uint8_t>(kind)) << 56) ^
                static_cast<uint64_t>(i * 2654435761u));
            ScatterItem it;
            it.kind = kind;
            it.x = (chunkX + detail::unit(h)) * cfg.chunkSize;
            it.y = (chunkY + detail::unit(detail::hash64(h + 1))) *
                   cfg.chunkSize;
            it.z = 0.0f;
            it.scale = 0.6f + detail::unit(detail::hash64(h + 2));
            it.rotation =
                detail::unit(detail::hash64(h + 3)) * 6.2831853f;
            it.variant = static_cast<uint32_t>(detail::hash64(h + 4) % 8);
            items.push_back(it);
        }
    }
    return items;
}

// Stream everything within radiusChunks of the player. Call when the
// player crosses a chunk boundary; cost is O(radius^2), independent of
// world size -- this is the "generates as you play" hook.
inline std::vector<ScatterItem> streamAround(float playerX, float playerY,
                                             ZoneKind zone,
                                             const ScatterConfig& cfg) {
    int cx = static_cast<int>(std::floor(playerX / cfg.chunkSize));
    int cy = static_cast<int>(std::floor(playerY / cfg.chunkSize));
    std::vector<ScatterItem> all;
    for (int dx = -cfg.radiusChunks; dx <= cfg.radiusChunks; ++dx)
        for (int dy = -cfg.radiusChunks; dy <= cfg.radiusChunks; ++dy) {
            auto chunk = generateChunk(cx + dx, cy + dy, zone, cfg);
            all.insert(all.end(), chunk.begin(), chunk.end());
        }
    return all;
}

}  // namespace procedural

#endif
