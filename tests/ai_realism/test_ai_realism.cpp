// Standalone tests: g++ -std=c++17 -I rwengine/src tests/ai_realism/test_ai_realism.cpp -o /tmp/t && /tmp/t
#include <cassert>
#include <cstdio>
#include "render/ProceduralScatter.hpp"
#include "core/TouchControls.hpp"
#include "render/RealismV2.hpp"
#include "render/FaceRealism.hpp"
#include <cmath>

int main() {
    using namespace procedural;
    ScatterConfig cfg;
    auto a = generateChunk(3, -2, ZoneKind::Urban, cfg);
    auto b = generateChunk(3, -2, ZoneKind::Urban, cfg);
    assert(a.size() == b.size() && !a.empty());
    for (size_t i = 0; i < a.size(); ++i)
        assert(a[i].x == b[i].x && a[i].y == b[i].y);  // deterministic
    auto rural = generateChunk(3, -2, ZoneKind::Rural, cfg);
    assert(rural.size() != a.size());                  // zone matters
    auto streamed = streamAround(100.0f, 100.0f, ZoneKind::Suburban, cfg);
    assert(streamed.size() > a.size());                // radius streaming
    for (auto& it : streamed)
        assert(it.scale >= 0.6f && it.scale <= 1.6f);

    using namespace touch;
    Joystick j; j.begin({0.2f, 0.7f}); j.move({0.2f, 0.59f});
    assert(j.magnitude() > 0.9f);                      // full push up
    j.move({0.205f, 0.705f}); assert(j.magnitude() == 0.0f);  // deadzone
    Movement m; m.setSprint(true); m.update(0.016f);
    assert(m.speedScale > 1.5f);
    m.pressCrouchSlide(); assert(m.sliding());         // sprint->slide
    m.update(1.0f); assert(!m.sliding() && m.crouched);
    Movement ads; ads.setAds(true); ads.update(0.016f);
    assert(ads.speedScale < 0.5f && ads.aimSensitivity < 0.6f);
    bool fireHit = false;
    for (auto& z : layout())
        if (z.button == Button::Fire) fireHit = hit(z, z.centre, 16.0f/9.0f);
    assert(fireHit);
    PerfScaler ps;
    for (int i = 0; i < 60; ++i) ps.sample(33.0f);
    assert(ps.renderScale < 1.0f && ps.scatterDensity < 1.0f);
    // ---- Realism v2: grade / exposure / atmosphere / budget ----
    using namespace realism;
    assert(presetForTime(13.f, 0.f) == GradePreset::Natural);
    assert(presetForTime(18.5f, 0.f) == GradePreset::GoldenHour);
    assert(presetForTime(23.f, 0.f) == GradePreset::NightCity);
    assert(presetForTime(12.f, 0.9f) == GradePreset::Overcast);
    auto cinema = gradeFor(GradePreset::Cinema);
    assert(cinema.grain > gradeFor(GradePreset::Natural).grain);
    auto blended = blendGrade(gradeFor(GradePreset::Natural), cinema, 0.5f);
    assert(blended.contrast > 1.0f && blended.contrast < cinema.contrast);
    AutoExposure ae;
    for (int i = 0; i < 600; ++i) ae.update(0.10f, 0.016f);  // dark scene
    assert(ae.exposure > 1.3f && ae.exposure <= ae.maxExposure);
    float before = ae.exposure;
    ae.update(0.10f, 0.016f);
    assert(std::fabs(ae.exposure - before) <= 0.041f);  // no pumping/strobe
    AutoExposure ae2;
    for (int i = 0; i < 600; ++i) ae2.update(0.95f, 0.016f); // bright scene
    assert(ae2.exposure < 0.8f && ae2.exposure >= ae2.minExposure);
    assert(historyBlend(0.f, 0.f) > 0.9f);               // still = stable
    assert(historyBlend(40.f, 3.f) < 0.35f);             // fast = no ghosting
    CameraFilm film;
    assert(film.motionBlurUv(0.f, 60.f) == 0.f);
    assert(film.motionBlurUv(2.f, 60.f) > 0.f);
    assert(film.motionBlurUv(20.f, 60.f) <= 0.035f);     // capped subtle
    assert(film.circleOfConfusion(film.focusDistance) == 0.f);
    assert(film.circleOfConfusion(2.f) > film.circleOfConfusion(20.f));
    auto noon = atmosphereFor(13.f, 0.f, 0.f);
    auto dusk = atmosphereFor(17.6f, 0.f, 0.f);
    auto night = atmosphereFor(0.f, 0.f, 0.f);
    assert(noon.sunIntensity > dusk.sunIntensity);
    assert(dusk.sunWarmth > noon.sunWarmth);             // orange horizon
    assert(night.sunIntensity == 0.f);
    assert(atmosphereFor(12.f, 1.f, 1.f).fogDensity > noon.fogDensity);
    Wetness wet;
    for (int i = 0; i < 600; ++i) wet.update(1.f, 0.016f);
    assert(wet.wet > 0.8f && wet.reflectionStrength() > 0.5f);
    float wetBefore = wet.wet;
    for (int i = 0; i < 60; ++i) wet.update(0.f, 0.016f);
    assert(wet.wet < wetBefore && wet.wet > 0.6f);       // dries slowly
    auto weak = budgetForRenderScale(0.5f);
    assert(weak.dofTaps == 0 && !weak.grain && weak.motionBlurTaps <= 3);
    auto strong = budgetForRenderScale(1.0f);
    assert(strong.dofTaps == 8 && strong.grain);
    // ---- Face realism ----
    FaceParams fp;
    assert(faceDetailAtDistance(2.f, fp) > faceDetailAtDistance(20.f, fp));
    assert(faceDetailAtDistance(30.f, fp) == 0.f);
    assert(identityPreserved(0.02f, -0.03f, 0.01f, fp));
    assert(!identityPreserved(0.20f, 0.f, 0.f, fp));     // identity guard
    assert(skinRoughness(1.f) < skinRoughness(0.f));     // T-zone oilier
    assert(fp.teethWhiteness < 1.0f);                    // ivory, not CG white
    assert(!faceBudgetForRenderScale(0.5f).catchlight);
    assert(faceBudgetForRenderScale(1.0f).catchlight);
    std::printf("ALL TESTS PASS (chunk=%zu streamed=%zu)\n",
                a.size(), streamed.size());
    return 0;
}
