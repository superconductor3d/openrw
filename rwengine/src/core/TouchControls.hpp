#ifndef _RWENGINE_TOUCHCONTROLS_HPP_
#define _RWENGINE_TOUCHCONTROLS_HPP_

// Mobile touch controls + CoD-style movement feel. Pure logic (no GL, no
// platform headers, no assets) so it unit-tests anywhere; the platform
// layer (Android/iOS) feeds touch points in and reads actions out, and
// draws the HUD from layout() coordinates.
//
// Layout (normalised 0..1 screen space, origin top-left):
//   left thumb  : virtual move joystick (floating origin)
//   right thumb : drag to look/aim; FIRE big button, ADS toggle,
//                 JUMP, CROUCH/SLIDE, SPRINT, RELOAD, WEAPON swap
// Movement feel: sprint, ADS slows move + tightens aim, crouch, and
// sprint->crouch triggers a slide with decay (CoD-style).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace touch {

struct Vec2 { float x = 0, y = 0; };

enum class Button : uint8_t {
    Fire, Ads, Jump, CrouchSlide, Sprint, Reload, WeaponSwap, Interact
};

struct ButtonZone { Button button; Vec2 centre; float radius; };

inline std::vector<ButtonZone> layout() {
    return {
        {Button::Fire,        {0.86f, 0.62f}, 0.085f},
        {Button::Ads,         {0.74f, 0.72f}, 0.055f},
        {Button::Jump,        {0.93f, 0.82f}, 0.050f},
        {Button::CrouchSlide, {0.80f, 0.86f}, 0.050f},
        {Button::Sprint,      {0.16f, 0.86f}, 0.050f},
        {Button::Reload,      {0.66f, 0.84f}, 0.045f},
        {Button::WeaponSwap,  {0.93f, 0.40f}, 0.045f},
        {Button::Interact,    {0.60f, 0.60f}, 0.045f},
    };
}

inline bool hit(const ButtonZone& z, Vec2 p, float aspect) {
    float dx = (p.x - z.centre.x) * aspect, dy = p.y - z.centre.y;
    return dx * dx + dy * dy <= z.radius * z.radius;
}

// Floating-origin joystick: origin set where the thumb lands (left half),
// value clamped to unit circle, deadzone applied.
struct Joystick {
    bool active = false;
    Vec2 origin, value;  // value in [-1,1]^2, magnitude <= 1
    void begin(Vec2 p) { active = true; origin = p; value = {}; }
    void move(Vec2 p, float radius = 0.11f) {
        if (!active) return;
        Vec2 d{(p.x - origin.x) / radius, (p.y - origin.y) / radius};
        float m = std::sqrt(d.x * d.x + d.y * d.y);
        if (m > 1.0f) { d.x /= m; d.y /= m; m = 1.0f; }
        value = (m < 0.12f) ? Vec2{} : d;  // deadzone
    }
    void end() { active = false; value = {}; }
    float magnitude() const {
        return std::sqrt(value.x * value.x + value.y * value.y);
    }
};

// CoD-style locomotion state machine.
struct Movement {
    bool sprinting = false, crouched = false, ads = false, airborne = false;
    float slideTime = 0.0f;      // seconds remaining in slide
    float speedScale = 1.0f;     // multiply base move speed
    float aimSensitivity = 1.0f; // multiply look sensitivity

    void setSprint(bool on) { if (!ads && !crouched) sprinting = on; }
    void setAds(bool on) { ads = on; if (on) sprinting = false; }
    void pressCrouchSlide() {
        if (sprinting && slideTime <= 0.0f) {  // sprint + crouch = slide
            slideTime = 0.65f; sprinting = false; crouched = true;
        } else {
            crouched = !crouched;
        }
    }
    void update(float dt) {
        if (slideTime > 0.0f) slideTime = std::max(0.0f, slideTime - dt);
        if (slideTime > 0.0f)      speedScale = 1.0f + 0.9f * (slideTime / 0.65f);
        else if (ads)              speedScale = 0.45f;
        else if (crouched)         speedScale = 0.55f;
        else if (sprinting)        speedScale = 1.55f;
        else                       speedScale = 1.0f;
        aimSensitivity = ads ? 0.55f : 1.0f;
    }
    bool sliding() const { return slideTime > 0.0f; }
};

// Mobile performance scaling: pick render scale + scatter density from
// measured frame time so weaker phones hold frame rate.
struct PerfScaler {
    float renderScale = 1.0f;    // 0.5 .. 1.0 of native resolution
    float scatterDensity = 1.0f; // feeds ProceduralScatter density
    float emaMs = 16.7f;
    void sample(float frameMs) {
        emaMs = emaMs * 0.9f + frameMs * 0.1f;
        if (emaMs > 20.0f && renderScale > 0.5f) {
            renderScale = std::max(0.5f, renderScale - 0.1f);
            scatterDensity = std::max(0.3f, scatterDensity - 0.15f);
        } else if (emaMs < 13.0f && renderScale < 1.0f) {
            renderScale = std::min(1.0f, renderScale + 0.05f);
            scatterDensity = std::min(1.0f, scatterDensity + 0.1f);
        }
    }
};

}  // namespace touch

#endif
