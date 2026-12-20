// Standalone tests: g++ -std=c++17 -I rwengine/src tests/ai_realism/test_ai_realism.cpp -o /tmp/t && /tmp/t
#include <cassert>
#include <cstdio>
#include "render/ProceduralScatter.hpp"
#include "core/TouchControls.hpp"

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
    std::printf("ALL TESTS PASS (chunk=%zu streamed=%zu)\n",
                a.size(), streamed.size());
    return 0;
}
