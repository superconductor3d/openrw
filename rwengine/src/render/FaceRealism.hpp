#ifndef _RWENGINE_FACEREALISM_HPP_
#define _RWENGINE_FACEREALISM_HPP_

// Face realism: make faces read as real skin/eyes/teeth in footage,
// while keeping the character's identity. Pure CPU model (testable),
// drives GameShaders::Face uniforms + tools/ai_realism/enhance_faces.py.
//
// Plain limit: this improves texture + shading. Head geometry is still
// low-poly (silhouette, ears, nose bridge, jaw) and facial animation
// is still the original bones/blendshapes -- close-ups will still read
// game-like. No likeness of any real person is generated or shipped;
// enhancement runs only on textures from the user's own game copy.

#include <algorithm>
#include <cmath>
#include "render/RealismV2.hpp"

namespace realism {

struct FaceParams {
    // Skin: wrap diffuse = fake subsurface scattering (light bleeds
    // around nose/ears/cheeks like real skin, terminator goes warm).
    float sssWrap = 0.45f;
    float sssWarmth = 0.35f;      // red shift in the wrap zone
    float skinSpecular = 0.28f;   // oiliness sheen (T-zone higher in map)
    float poreDetail = 0.6f;      // detail-normal strength, close range
    // Eyes: wet, glossy, catchlight -- dead eyes kill realism fastest.
    float eyeWetness = 0.9f;
    float irisDetail = 0.7f;
    float catchlight = 0.8f;
    // Teeth: enamel is translucent ivory, never pure white.
    float teethWhiteness = 0.82f; // capped: 1.0 looks fake/CG
    float teethGloss = 0.45f;
    // Identity guard: enhancement may add detail, not change who it is.
    float maxMeanColourShift = 0.06f;  // per-channel, 0..1
};

// Detail fades with distance (pores at 50 m = shimmer/noise, and wasted
// mobile fill). Full detail inside 3 m, gone by 25 m.
inline float faceDetailAtDistance(float distM, const FaceParams& p) {
    float t = clampf((25.0f - distM) / 22.0f, 0.0f, 1.0f);
    return p.poreDetail * t * t;
}

// Identity check for enhanced face textures: mean colour must stay
// within tolerance of the original (skin tone / identity preserved).
inline bool identityPreserved(float meanShiftR, float meanShiftG,
                              float meanShiftB, const FaceParams& p) {
    float m = std::max({std::fabs(meanShiftR), std::fabs(meanShiftG),
                        std::fabs(meanShiftB)});
    return m <= p.maxMeanColourShift;
}

// Skin specular by zone heuristic for the roughness map the tool
// writes: forehead/nose (T-zone) oilier than cheeks/jaw.
inline float skinRoughness(float tZone01) {
    return lerpf(0.62f, 0.38f, clampf(tZone01, 0.0f, 1.0f));
}

// Mobile budget: face detail normal + SSS always (cheap, big win);
// eye catchlight pass only above the weak-phone tier.
struct FaceBudget { bool detailNormal = true; bool catchlight = true; };
inline FaceBudget faceBudgetForRenderScale(float renderScale) {
    FaceBudget b;
    if (renderScale < 0.65f) b.catchlight = false;
    return b;
}

}  // namespace realism
#endif
