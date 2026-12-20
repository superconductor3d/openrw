#ifndef _RWENGINE_QUALITY_HPP_
#define _RWENGINE_QUALITY_HPP_

// Graphics quality presets + auto quality. Pure logic; renderer/loader
// apply the values (anisotropy + mip bias in LoaderTXD, FXAA uniform in
// the post shader, render scale + draw distance + LOD in GameRenderer /
// ObjectRenderer). Fixes the old quality gaps: no anisotropic filtering
// (blurry roads at angle), no AA (jagged edges), fixed short draw
// distance (pop-in), no resolution scaling on weak phones.

#include <algorithm>
#include <cmath>

namespace quality {

enum class Preset { Low, Medium, High, Ultra };

struct Settings {
    float renderScale = 1.0f;      // 0.5..1.25 of native (supersample >1)
    float anisotropy = 8.f;        // 1..16, texture filtering at angles
    float mipBias = -0.5f;         // negative = sharper distant textures
    float fxaa = 1.0f;             // 0 off .. 1 full FXAA in post pass
    float drawDistanceFactor = 2.0f;  // x upstream 1.5 object distance
    float lodBias = 0.f;           // + keeps high-detail models farther
    float vehicleDistance = 420.f; // metres (upstream fixed 280)
    float scatterDensity = 1.0f;   // procedural scenery density
    int postTapBudget = 8;         // motion-blur/DOF taps (RealismV2)
};

inline Settings settingsFor(Preset p) {
    switch (p) {
        case Preset::Low:  // weak phones: hold 30fps first
            return {0.6f, 2.f, 0.f, 0.7f, 1.0f, -1.f, 240.f, 0.35f, 3};
        case Preset::Medium:
            return {0.8f, 4.f, -0.25f, 1.0f, 1.5f, 0.f, 340.f, 0.7f, 5};
        case Preset::High:  // default: sharp, long view, full FXAA
            return {1.0f, 8.f, -0.5f, 1.0f, 2.2f, 1.f, 460.f, 1.0f, 8};
        case Preset::Ultra:  // strong PC: supersample + max distance
            return {1.25f, 16.f, -1.0f, 1.0f, 3.0f, 2.f, 620.f, 1.3f, 8};
    }
    return settingsFor(Preset::High);
}

// Clamp anisotropy to what the GPU actually supports.
inline float clampAnisotropy(float wanted, float gpuMax) {
    if (gpuMax < 1.f) return 1.f;
    return std::max(1.f, std::min(wanted, gpuMax));
}
// Effective object draw distance for a model with base distance `base`.
inline float effectiveDrawDistance(float base, const Settings& s) {
    return base * s.drawDistanceFactor;
}
// LOD selection distance: lodBias pushes detail swap farther out.
inline float lodSwapDistance(float base, const Settings& s) {
    return base * (1.f + 0.35f * s.lodBias);
}
// Framebuffer size for a viewport at this render scale (min 320x180).
inline void framebufferSize(int vpW, int vpH, const Settings& s,
                            int& outW, int& outH) {
    outW = std::max(320, static_cast<int>(vpW * s.renderScale));
    outH = std::max(180, static_cast<int>(vpH * s.renderScale));
}

// Auto quality: step preset down when frame time stays high, back up
// (slowly, with hysteresis) when there's headroom. Never oscillates fast.
struct AutoQuality {
    Preset preset = Preset::High;
    float emaMs = 16.7f;
    float sinceChange = 0.f;
    void sample(float frameMs, float dt) {
        emaMs = emaMs * 0.95f + frameMs * 0.05f;
        sinceChange += dt;
        if (sinceChange < 2.0f) return;  // hysteresis window
        if (emaMs > 26.f && preset != Preset::Low) {
            preset = static_cast<Preset>(static_cast<int>(preset) - 1);
            sinceChange = 0.f;
        } else if (emaMs < 12.f && preset != Preset::High) {
            // Auto never climbs to Ultra (supersampling is opt-in).
            preset = static_cast<Preset>(static_cast<int>(preset) + 1);
            sinceChange = 0.f;
        }
    }
    Settings settings() const { return settingsFor(preset); }
};

}  // namespace quality

#endif
