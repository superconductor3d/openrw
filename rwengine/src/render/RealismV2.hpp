#ifndef _RWENGINE_REALISMV2_HPP_
#define _RWENGINE_REALISMV2_HPP_

// Realism v2: "real life video" camera/grade/atmosphere model.
// Pure CPU math (no GL/glm) so it is unit-testable standalone and can
// drive shader uniforms in GameRenderer. Everything here is an
// approximation tuned for mobile budgets: it makes the existing
// geometry/textures read like camera footage; it does not invent
// photoreal detail (see AI_REALISM_MOBILE.md plain limits).

#include <algorithm>
#include <cmath>

namespace realism {

inline float clampf(float v, float lo, float hi) {
    return std::min(hi, std::max(lo, v));
}
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- grade
enum class GradePreset { Natural, Cinema, GoldenHour, Overcast, NightCity };

struct Grade {
    float exposure = 1.0f;     // linear multiplier before tonemap
    float contrast = 1.0f;     // around mid grey
    float saturation = 1.0f;
    float vibrance = 0.25f;    // saturation that protects saturated hues
    float temperature = 0.0f;  // -1 cool .. +1 warm (white balance)
    float tint = 0.0f;         // -1 green .. +1 magenta
    float lift = 0.0f;         // shadow lift (film blacks, not crushed)
    float grain = 0.02f;       // film grain strength (luma, subtle)
    float vignette = 0.18f;
};

inline Grade gradeFor(GradePreset p) {
    Grade g;
    switch (p) {
        case GradePreset::Natural: break;
        case GradePreset::Cinema:
            g.contrast = 1.12f; g.saturation = 0.92f; g.vibrance = 0.18f;
            g.temperature = 0.08f; g.lift = 0.015f; g.grain = 0.035f;
            g.vignette = 0.28f; break;
        case GradePreset::GoldenHour:
            g.exposure = 1.05f; g.contrast = 1.06f; g.saturation = 1.08f;
            g.temperature = 0.35f; g.tint = 0.05f; g.grain = 0.025f; break;
        case GradePreset::Overcast:
            g.exposure = 1.02f; g.contrast = 0.94f; g.saturation = 0.85f;
            g.temperature = -0.12f; g.lift = 0.02f; g.grain = 0.02f; break;
        case GradePreset::NightCity:
            g.exposure = 1.15f; g.contrast = 1.10f; g.saturation = 1.05f;
            g.temperature = -0.18f; g.tint = 0.08f; g.lift = 0.01f;
            g.grain = 0.05f; g.vignette = 0.32f; break;
    }
    return g;
}

// Pick a preset from time of day + wet/overcast amount, smoothly the
// caller's job to cross-fade (temporal stability below).
inline GradePreset presetForTime(float hour, float overcast01) {
    float h = std::fmod(hour, 24.0f); if (h < 0) h += 24.0f;
    if (h < 5.5f || h >= 20.0f) return GradePreset::NightCity;
    if ((h >= 6.0f && h < 8.5f) || (h >= 17.0f && h < 20.0f))
        return GradePreset::GoldenHour;
    if (overcast01 > 0.55f) return GradePreset::Overcast;
    return GradePreset::Natural;
}

inline Grade blendGrade(const Grade& a, const Grade& b, float t) {
    t = clampf(t, 0.0f, 1.0f); Grade g;
    g.exposure = lerpf(a.exposure, b.exposure, t);
    g.contrast = lerpf(a.contrast, b.contrast, t);
    g.saturation = lerpf(a.saturation, b.saturation, t);
    g.vibrance = lerpf(a.vibrance, b.vibrance, t);
    g.temperature = lerpf(a.temperature, b.temperature, t);
    g.tint = lerpf(a.tint, b.tint, t);
    g.lift = lerpf(a.lift, b.lift, t);
    g.grain = lerpf(a.grain, b.grain, t);
    g.vignette = lerpf(a.vignette, b.vignette, t);
    return g;
}

// ------------------------------------------------------- auto exposure
// Eye/camera adaptation: slow, clamped, deadband so it never pumps.
// Feed average scene luminance (0..1-ish); read exposure multiplier.
struct AutoExposure {
    float exposure = 1.0f;
    float targetLuma = 0.42f;   // mid-grey aim for footage look
    float minExposure = 0.55f, maxExposure = 1.9f;
    float adaptPerSec = 0.65f;  // fraction of the gap closed per second
    void update(float avgLuma, float dtSec) {
        if (avgLuma <= 0.001f || dtSec <= 0.0f) return;
        float want = clampf(targetLuma / avgLuma, minExposure, maxExposure);
        // Deadband: ignore <3% changes (temporal stability).
        if (std::fabs(want - exposure) / exposure < 0.03f) return;
        float k = 1.0f - std::exp(-adaptPerSec * std::min(dtSec, 0.25f));
        // Hard cap per frame so a cut/flash cannot strobe exposure.
        float step = clampf((want - exposure) * k, -0.04f, 0.04f);
        exposure = clampf(exposure + step, minExposure, maxExposure);
    }
};

// ------------------------------------------------- temporal stability
// History blend for temporal AA / accumulation approximations: still
// camera keeps most history (stable, less shimmer), fast motion
// rejects history (no ghosting/smearing trails).
inline float historyBlend(float cameraSpeed, float angularSpeed) {
    float motion = clampf(cameraSpeed / 30.0f + angularSpeed / 2.5f, 0.0f, 1.0f);
    return lerpf(0.92f, 0.25f, motion * motion);
}
// Smooth a value toward a target with a per-second rate (grade, wetness,
// focus pulls): no visible pops when presets/weather change.
inline float smoothToward(float cur, float target, float ratePerSec, float dt) {
    float k = 1.0f - std::exp(-ratePerSec * clampf(dt, 0.0f, 0.25f));
    return cur + (target - cur) * k;
}

// ------------------------------------------------------------ camera
struct CameraFilm {
    float shutterAngleDeg = 180.0f;  // 180 = classic film motion blur
    float aperture = 2.8f;           // f-number for DOF strength
    float focusDistance = 25.0f;     // metres
    float lensDistortion = -0.06f;   // subtle barrel (phone/wide lens)
    float chromaticAberration = 0.35f; // texels at frame edge, subtle
    // Motion-blur tap length in UV from angular speed (rad/s) at fps.
    float motionBlurUv(float angularSpeed, float fps) const {
        float shutter = clampf(shutterAngleDeg, 0.0f, 360.0f) / 360.0f;
        float perFrame = angularSpeed * shutter / std::max(fps, 1.0f);
        return clampf(perFrame * 0.35f, 0.0f, 0.035f);  // capped, subtle
    }
    // Circle of confusion (UV radius) for a subject at dist metres.
    float circleOfConfusion(float dist) const {
        if (dist <= 0.1f) return 0.0f;
        float coc = std::fabs(dist - focusDistance) /
                    std::max(dist, focusDistance);
        coc *= 2.8f / std::max(aperture, 0.7f);   // wider aperture = more blur
        return clampf(coc * 0.012f, 0.0f, 0.018f);
    }
};

// ------------------------------------------------------- sky/sun/fog
struct Atmosphere {
    float sunElevation = 0.5f;    // -1..1 (sin of elevation)
    float sunWarmth = 0.0f;       // 0 white noon .. 1 deep orange horizon
    float sunIntensity = 1.0f;
    float haze = 0.25f;           // horizon haze / aerial perspective
    float fogDensity = 0.35f;     // 0..1 scaled in shader
    float ambientOcclusion = 0.35f; // contact darkening strength
};
// hour 0..24, overcast/wet 0..1. Deterministic, smooth in hour.
inline Atmosphere atmosphereFor(float hour, float overcast01, float wet01) {
    Atmosphere a;
    float h = std::fmod(hour, 24.0f); if (h < 0) h += 24.0f;
    // Sun peaks ~13:00, below horizon at night (matches game clock).
    float dayT = (h - 6.0f) / 12.0f;                    // 0 sunrise,1 sunset
    a.sunElevation = std::sin(clampf(dayT, -0.25f, 1.25f) * 3.14159265f);
    float low = clampf(1.0f - std::fabs(a.sunElevation), 0.0f, 1.0f);
    a.sunWarmth = (a.sunElevation > -0.05f) ? low * low : 0.0f;
    a.sunIntensity = clampf(a.sunElevation * 1.6f, 0.0f, 1.0f) *
                     (1.0f - 0.75f * clampf(overcast01, 0.0f, 1.0f));
    a.haze = clampf(0.22f + 0.45f * overcast01 + 0.25f * a.sunWarmth, 0.0f, 1.0f);
    a.fogDensity = clampf(0.28f + 0.5f * overcast01 + 0.2f * wet01, 0.0f, 1.0f);
    a.ambientOcclusion = clampf(0.30f + 0.25f * overcast01, 0.0f, 0.65f);
    return a;
}

// ------------------------------------------------------------- wetness
// Rain wets surfaces fast, drying is slow: drives wet-reflection
// strength (sky/sun glints on upward faces) in the world shader.
struct Wetness {
    float wet = 0.0f;  // 0 dry .. 1 soaked
    void update(float rain01, float dtSec) {
        float target = clampf(rain01, 0.0f, 1.0f);
        float rate = (target > wet) ? 0.25f : 0.03f;  // wet fast, dry slow
        wet = clampf(smoothToward(wet, target, rate, dtSec), 0.0f, 1.0f);
    }
    float reflectionStrength() const { return wet * wet * 0.85f; }
};

// ---------------------------------------------------- mobile budget
// Map PerfScaler renderScale (0.5..1.0) to effect tap budgets so the
// film look survives on weak phones: fewer blur taps, grain/DOF off
// first, grade/exposure (cheap, biggest win) always on.
struct EffectBudget {
    int motionBlurTaps = 8;
    int dofTaps = 8;
    bool grain = true;
    bool chromaticAberration = true;
};
inline EffectBudget budgetForRenderScale(float renderScale) {
    EffectBudget b;
    if (renderScale < 0.65f) {          // weak phone: protect fps
        b.motionBlurTaps = 3; b.dofTaps = 0;
        b.grain = false; b.chromaticAberration = false;
    } else if (renderScale < 0.85f) {   // mid phone
        b.motionBlurTaps = 5; b.dofTaps = 4;
    }
    return b;
}

}  // namespace realism
#endif
