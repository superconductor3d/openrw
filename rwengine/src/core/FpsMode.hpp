#ifndef _RWENGINE_FPSMODE_HPP_
#define _RWENGINE_FPSMODE_HPP_

// Open-world first-person shooter mode + assault rifle. Pure logic (no GL,
// no platform headers, no assets) so it unit-tests anywhere; the platform
// layer feeds look/move/fire input (touch layout in TouchControls.hpp or
// mouse/keyboard) and the renderer draws the procedural viewmodel boxes,
// muzzle flash quad and tracer lines this header describes. The rifle is
// an original procedural model (boxes with dimensions) -- no copyrighted
// weapon model, texture, sound or animation is included or needed.
//
// Open world stays open world: FPS mode only moves the camera to the
// player's eyes and adds the rifle; map streaming, traffic and peds are
// untouched. Toggle back to third person at any time (e.g. in vehicles).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace fps {

struct Vec3 { float x = 0, y = 0, z = 0; };
inline Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 scale(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(Vec3 a) {
    float l = length(a);
    return l > 1e-6f ? scale(a, 1.f / l) : Vec3{0, 1, 0};
}
constexpr float kPi = 3.14159265f;
inline float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- camera
// First-person camera: yaw/pitch look, eye height by stance, head bob,
// FOV kicks (sprint widens, ADS narrows/zooms). World axes match OpenRW:
// x east, y north, z up; yaw 0 faces +y (north).
struct FpsCamera {
    float yaw = 0.f;          // radians
    float pitch = 0.f;        // radians, + up, clamped
    float eyeHeight = 1.62f;  // metres above feet, standing
    float fovDeg = 75.f;      // current (smoothed) vertical FOV
    float bobPhase = 0.f;
    float bobAmount = 0.f;    // metres, smoothed

    static constexpr float kPitchLimit = 1.45f;  // ~83 deg, no flip-over
    void look(float dYaw, float dPitch, float sensitivity = 1.f) {
        yaw += dYaw * sensitivity;
        pitch = clampf(pitch + dPitch * sensitivity, -kPitchLimit,
                       kPitchLimit);
        while (yaw > kPi) yaw -= 2.f * kPi;
        while (yaw < -kPi) yaw += 2.f * kPi;
    }
    Vec3 forward() const {
        float cp = std::cos(pitch);
        return {-std::sin(yaw) * cp, std::cos(yaw) * cp, std::sin(pitch)};
    }
    Vec3 right() const { return {std::cos(yaw), std::sin(yaw), 0.f}; }
    Vec3 eyePosition(Vec3 feet, bool crouched, bool sliding) const {
        float h = sliding ? 0.85f : (crouched ? 1.05f : eyeHeight);
        return {feet.x, feet.y, feet.z + h + bobAmount};
    }
    // stance: ads/sprint flags from touch::Movement; moveSpeed m/s.
    void update(float dt, bool ads, bool sprinting, float moveSpeed) {
        float targetFov = ads ? 50.f : (sprinting ? 82.f : 75.f);
        fovDeg = lerpf(fovDeg, targetFov, clampf(dt * 10.f, 0.f, 1.f));
        if (moveSpeed > 0.5f && !ads) {
            bobPhase += dt * moveSpeed * 1.6f;
            float target = std::sin(bobPhase) * 0.035f *
                           clampf(moveSpeed / 6.f, 0.f, 1.f);
            bobAmount = lerpf(bobAmount, target, clampf(dt * 12.f, 0.f, 1.f));
        } else {
            bobAmount = lerpf(bobAmount, 0.f, clampf(dt * 8.f, 0.f, 1.f));
        }
    }
};

// ------------------------------------------------------------- hit tests
struct Sphere { Vec3 centre; float radius; };
struct Aabb { Vec3 min, max; };
// Returns distance along ray to hit, or -1 for miss. dir must be unit.
inline float raySphere(Vec3 origin, Vec3 dir, const Sphere& s) {
    Vec3 oc{origin.x - s.centre.x, origin.y - s.centre.y,
            origin.z - s.centre.z};
    float b = dot(oc, dir);
    float c = dot(oc, oc) - s.radius * s.radius;
    float disc = b * b - c;
    if (disc < 0.f) return -1.f;
    float t = -b - std::sqrt(disc);
    return t >= 0.f ? t : -1.f;
}
inline float rayAabb(Vec3 origin, Vec3 dir, const Aabb& box) {
    float tmin = 0.f, tmax = 1e9f;
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {dir.x, dir.y, dir.z};
    const float lo[3] = {box.min.x, box.min.y, box.min.z};
    const float hi[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-8f) {
            if (o[i] < lo[i] || o[i] > hi[i]) return -1.f;
        } else {
            float inv = 1.f / d[i];
            float t0 = (lo[i] - o[i]) * inv, t1 = (hi[i] - o[i]) * inv;
            if (t0 > t1) std::swap(t0, t1);
            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);
            if (tmax < tmin) return -1.f;
        }
    }
    return tmin;
}

// ----------------------------------------------------------------- rifle
struct ShotEvent {
    bool fired = false;
    Vec3 origin, direction;   // hitscan ray (spread applied)
    float damage = 0.f;       // at muzzle; falloff applied by damageAt()
    bool dryFire = false;     // trigger pulled on empty mag
};

struct AssaultRifle {
    // Original generic assault-rifle tuning (CoD-like feel, own numbers).
    static constexpr int kMagSize = 30;
    static constexpr float kRpm = 750.f;
    static constexpr float kDamageClose = 34.f;   // 3 shots to kill (100hp)
    static constexpr float kDamageFar = 18.f;
    static constexpr float kFalloffStart = 25.f;  // metres
    static constexpr float kFalloffEnd = 70.f;
    static constexpr float kHeadshotMult = 1.6f;
    static constexpr float kReloadSec = 2.1f;
    static constexpr float kReloadEmptySec = 2.6f;
    static constexpr float kAdsTimeSec = 0.28f;

    int mag = kMagSize;
    int reserve = 90;
    float cooldown = 0.f;      // seconds until next shot allowed
    float reloadLeft = 0.f;    // >0 while reloading
    float adsBlend = 0.f;      // 0 hip .. 1 fully aimed
    float recoilPitch = 0.f;   // camera kick, radians, recovers
    float recoilYaw = 0.f;
    float flashLeft = 0.f;     // muzzle flash timer
    float adsTimeSec = kAdsTimeSec;  // FastMovement can shorten
    int shotsFired = 0;        // drives deterministic recoil pattern
    uint32_t rngState = 0x9e3779b9u;

    float nextRandom() {  // xorshift, deterministic per seed
        rngState ^= rngState << 13; rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return (rngState >> 8) * (1.f / 16777216.f);  // 0..1
    }
    bool reloading() const { return reloadLeft > 0.f; }
    bool canFire() const { return cooldown <= 0.f && !reloading(); }

    // Spread half-angle, radians. ADS tight, hip wide, moving wider.
    float spreadRad(bool moving) const {
        float hip = 0.035f, ads = 0.0015f;
        float s = lerpf(hip, ads, adsBlend);
        if (moving) s *= 1.5f;
        return s;
    }
    float damageAt(float distance, bool headshot) const {
        float t = clampf((distance - kFalloffStart) /
                             (kFalloffEnd - kFalloffStart),
                         0.f, 1.f);
        float d = lerpf(kDamageClose, kDamageFar, t);
        return headshot ? d * kHeadshotMult : d;
    }
    void startReload() {
        if (reloading() || mag == kMagSize || reserve <= 0) return;
        reloadLeft = (mag == 0) ? kReloadEmptySec : kReloadSec;
    }
    // Hold-to-fire automatic. Call every frame with trigger state.
    ShotEvent update(float dt, bool triggerHeld, bool adsHeld, bool moving,
                     Vec3 eye, Vec3 forward, Vec3 right, Vec3 up) {
        ShotEvent ev;
        cooldown = std::max(0.f, cooldown - dt);
        flashLeft = std::max(0.f, flashLeft - dt);
        // ADS blend in/out.
        float adsTarget = (adsHeld && !reloading()) ? 1.f : 0.f;
        float step = dt / std::max(adsTimeSec, 0.01f);
        adsBlend = clampf(adsBlend + (adsTarget > adsBlend ? step : -step),
                          0.f, 1.f);
        // Recoil recovery toward centre.
        float rec = std::exp(-dt * 7.f);
        recoilPitch *= rec; recoilYaw *= rec;
        if (reloading()) {
            reloadLeft -= dt;
            if (reloadLeft <= 0.f) {
                int take = std::min(kMagSize - mag, reserve);
                mag += take; reserve -= take;
            }
            return ev;
        }
        if (!triggerHeld || cooldown > 0.f) return ev;
        if (mag <= 0) {  // dry fire once per cooldown, auto-reload prompt
            ev.dryFire = true;
            cooldown = 0.25f;
            startReload();
            return ev;
        }
        --mag;
        ++shotsFired;
        cooldown = 60.f / kRpm;
        flashLeft = 0.045f;
        // Deterministic recoil pattern: mostly up, slight S-curve sideways.
        recoilPitch += lerpf(0.011f, 0.006f, adsBlend);
        recoilYaw += std::sin(shotsFired * 0.9f) * 0.0022f *
                     (1.f - adsBlend * 0.5f);
        // Spread: random point in cone around forward.
        float s = spreadRad(moving);
        float a = nextRandom() * 2.f * kPi;
        float r = std::sqrt(nextRandom()) * s;
        Vec3 dir = normalize(add(
            forward, add(scale(right, std::cos(a) * r),
                         scale(up, std::sin(a) * r))));
        ev.fired = true;
        ev.origin = eye;
        ev.direction = dir;
        ev.damage = kDamageClose;
        if (mag == 0) startReload();
        return ev;
    }
    bool muzzleFlashVisible() const { return flashLeft > 0.f; }
};

// Tracer: renderer draws a fading line from muzzle to hit point.
struct Tracer {
    Vec3 from, to;
    float life = 0.06f;  // seconds visible
    float age = 0.f;
    bool alive() const { return age < life; }
    float alpha() const { return clampf(1.f - age / life, 0.f, 1.f); }
};
struct TracerPool {
    std::vector<Tracer> tracers;
    void spawn(Vec3 from, Vec3 to) {
        if (tracers.size() > 64) tracers.erase(tracers.begin());
        tracers.push_back(Tracer{from, to, 0.06f, 0.f});
    }
    void update(float dt) {
        for (auto& t : tracers) t.age += dt;
        tracers.erase(std::remove_if(tracers.begin(), tracers.end(),
                                     [](const Tracer& t) {
                                         return !t.alive();
                                     }),
                      tracers.end());
    }
};

// ------------------------------------------------------- viewmodel rifle
// Original procedural assault rifle: named boxes in rifle-local space
// (x right, y forward, z up; metres). Renderer builds one mesh from these
// with flat colours/materials -- no external model or texture needed.
struct ViewBox {
    const char* part;
    Vec3 centre, size;       // metres
    float pitchDeg = 0.f;    // tilt around x (magazine curve, stock)
    uint32_t colour = 0x2b2f33;  // RGB
};
inline std::vector<ViewBox> assaultRifleModel() {
    const uint32_t polymer = 0x2b2f33, metal = 0x1c1e20, accent = 0x3a3f45;
    return {
        {"receiver",    {0, 0.00f, 0.00f},  {0.055f, 0.42f, 0.085f}, 0, metal},
        {"handguard",   {0, 0.34f, 0.005f}, {0.052f, 0.30f, 0.070f}, 0, polymer},
        {"barrel",      {0, 0.56f, 0.012f}, {0.024f, 0.20f, 0.024f}, 0, metal},
        {"muzzle",      {0, 0.68f, 0.012f}, {0.034f, 0.06f, 0.034f}, 0, accent},
        {"frontSight",  {0, 0.50f, 0.065f}, {0.012f, 0.02f, 0.05f}, 0, metal},
        {"rearSight",   {0, -0.10f, 0.065f},{0.04f, 0.05f, 0.045f}, 0, metal},
        {"carryRail",   {0, 0.16f, 0.052f}, {0.03f, 0.55f, 0.018f}, 0, accent},
        {"magazine",    {0, 0.06f, -0.13f}, {0.042f, 0.075f, 0.20f}, 14, polymer},
        {"magBase",     {0, 0.085f, -0.235f},{0.048f, 0.09f, 0.025f}, 14, accent},
        {"grip",        {0, -0.13f, -0.10f}, {0.04f, 0.055f, 0.13f}, -18, polymer},
        {"triggerGuard",{0, -0.03f, -0.065f},{0.02f, 0.11f, 0.02f}, 0, metal},
        {"stock",       {0, -0.34f, -0.01f}, {0.045f, 0.26f, 0.075f}, 4, polymer},
        {"buttPad",     {0, -0.48f, -0.02f}, {0.05f, 0.03f, 0.11f}, 4, metal},
        {"chargingHandle",{0, -0.23f, 0.03f},{0.07f, 0.03f, 0.02f}, 0, accent},
        {"ejectionPort",{0.029f, 0.02f, 0.01f},{0.004f, 0.09f, 0.035f}, 0, accent},
        {"selector",    {-0.03f, -0.09f, -0.01f},{0.008f, 0.05f, 0.015f}, 0, accent},
    };
}
inline Vec3 muzzleLocal() { return {0.f, 0.72f, 0.012f}; }  // flash/tracer start
inline Vec3 sightLocal() { return {0.f, 0.0f, 0.09f}; }    // ADS aligns to eye

// Viewmodel placement: hip (lower right, angled), ADS (centred, sights on
// eye line), sprint (tilted down), reload (dipped/rolled). Renderer
// applies offset+rotations in camera space; bob/sway added by caller.
struct ViewmodelPose {
    Vec3 offset;             // camera-space metres (x right, y fwd, z up)
    float yawDeg = 0, pitchDeg = 0, rollDeg = 0;
};
inline ViewmodelPose viewmodelPose(float adsBlend, bool sprinting,
                                   float reloadProgress,  // 0..1 or <0 none
                                   float recoilKick) {    // 0..1 recent shot
    ViewmodelPose hip{{0.16f, 0.42f, -0.17f}, -4.f, 2.f, 0.f};
    // ADS: sight line (z=+0.09 local) sits on eye axis -> offset z=-0.09.
    ViewmodelPose ads{{0.f, 0.34f, -0.09f}, 0.f, 0.f, 0.f};
    ViewmodelPose p;
    p.offset = {lerpf(hip.offset.x, ads.offset.x, adsBlend),
                lerpf(hip.offset.y, ads.offset.y, adsBlend),
                lerpf(hip.offset.z, ads.offset.z, adsBlend)};
    p.yawDeg = lerpf(hip.yawDeg, ads.yawDeg, adsBlend);
    p.pitchDeg = lerpf(hip.pitchDeg, ads.pitchDeg, adsBlend);
    if (sprinting && adsBlend < 0.1f) {  // sprint carry tilt
        p.yawDeg -= 28.f; p.pitchDeg -= 12.f; p.rollDeg += 18.f;
        p.offset.x += 0.05f; p.offset.z -= 0.04f;
    }
    if (reloadProgress >= 0.f) {  // dip + roll through reload
        float s = std::sin(clampf(reloadProgress, 0.f, 1.f) * kPi);
        p.pitchDeg -= 38.f * s; p.rollDeg += 24.f * s;
        p.offset.z -= 0.09f * s;
    }
    p.offset.y -= 0.035f * clampf(recoilKick, 0.f, 1.f);  // kick back
    p.pitchDeg += 2.5f * clampf(recoilKick, 0.f, 1.f);    // muzzle rise
    return p;
}

// Crosshair gap in pixels from current spread (HUD); hidden-ish in ADS.
inline float crosshairGapPx(float spreadRad, float fovDeg, float screenH) {
    float pxPerRad = screenH / (fovDeg * kPi / 180.f);
    return 4.f + spreadRad * pxPerRad;
}

// ------------------------------------------------------------- bodycam
// Very wide bodycam POV: chest-mounted camera (lower than eyes), wide
// fisheye lens, sway/tilt/breathing/footstep jolt with movement, hands +
// rifle low in frame, optional REC/timestamp HUD. Toggleable; mobile
// cost is shader uniforms only (distortion/CA already in post pass).
struct Bodycam {
    bool enabled = true;
    bool hudOverlay = true;      // REC dot + timestamp + battery
    float fovDeg = 115.f;        // very wide (bodycam/action-cam)
    float chestHeight = 1.35f;   // metres, below eye line
    float lensDistortion = -0.32f;  // negative = barrel/fisheye in shader
    float chromaticAberration = 1.6f;  // texels at edges
    float vignette = 0.55f;
    float rollDeg = 0.f;         // camera tilt, smoothed
    float swayX = 0.f, swayZ = 0.f;
    float breathPhase = 0.f;
    float jolt = 0.f;            // footstep/landing kick, decays
    float turnRate = 0.f;        // smoothed yaw velocity for tilt lag

    // strafe: -1 left..+1 right; yawVel rad/s; speed m/s.
    void update(float dt, float strafe, float yawVel, float speed,
                bool sprinting, bool grounded) {
        breathPhase += dt * (sprinting ? 2.6f : 1.1f);
        turnRate = lerpf(turnRate, yawVel, clampf(dt * 8.f, 0.f, 1.f));
        // Tilt into strafes, lag/lean on fast turns (bodycam feel).
        float targetRoll = clampf(-strafe * 4.5f - turnRate * 6.f,
                                  -11.f, 11.f);
        rollDeg = lerpf(rollDeg, targetRoll, clampf(dt * 7.f, 0.f, 1.f));
        float amp = clampf(speed / 7.f, 0.f, 1.2f);
        swayX = std::sin(breathPhase * 2.2f) * 0.018f * (0.4f + amp);
        swayZ = std::sin(breathPhase * 4.4f) * 0.022f * amp +
                std::sin(breathPhase) * 0.006f;  // breathing
        if (!grounded) jolt = std::max(jolt, 0.02f);
        jolt *= std::exp(-dt * 9.f);
    }
    void onFootstep(float speed) { jolt = std::max(jolt, 0.012f + speed * 0.002f); }
    void onLand(float fallSpeed) { jolt = std::max(jolt, clampf(fallSpeed * 0.012f, 0.f, 0.09f)); }
    Vec3 cameraPosition(Vec3 feet, Vec3 right) const {
        return {feet.x + right.x * swayX, feet.y + right.y * swayX,
                feet.z + chestHeight + swayZ - jolt};
    }
    // Hands/rifle sit low in the wide frame, more visible than FPS hip.
    ViewmodelPose viewmodel(float adsBlend, bool sprinting,
                            float reloadProgress, float recoilKick) const {
        ViewmodelPose p = viewmodelPose(adsBlend, sprinting,
                                        reloadProgress, recoilKick);
        if (enabled && adsBlend < 0.5f) {
            p.offset.x = lerpf(0.10f, p.offset.x, adsBlend * 2.f);
            p.offset.z = lerpf(-0.30f, p.offset.z, adsBlend * 2.f);
            p.offset.y += 0.06f;  // farther out, wide lens shows more
            p.rollDeg += rollDeg * 0.6f;  // rifle rolls with body
        }
        return p;
    }
    // HUD overlay model (renderer draws text; toggle hudOverlay).
    bool recDotVisible(float timeSec) const {
        return hudOverlay && (std::fmod(timeSec, 1.2f) < 0.8f);  // blink
    }
    float batteryPct(float sessionSec) const {
        return clampf(100.f - sessionSec / 36.f, 5.f, 100.f);  // ~1h drain
    }
};
// Format bodycam timestamp "2026-12-20 04:12:34" from broken-down time.
inline void formatTimestamp(char* buf, int bufSize, int year, int month,
                            int day, int hour, int min, int sec) {
    // Manual formatting, no locale/printf dependency in header logic.
    auto put2 = [&](int pos, int v) {
        if (pos + 1 < bufSize) {
            buf[pos] = static_cast<char>('0' + (v / 10) % 10);
            buf[pos + 1] = static_cast<char>('0' + v % 10);
        }
    };
    if (bufSize < 20) { if (bufSize > 0) buf[0] = '\0'; return; }
    buf[0] = static_cast<char>('0' + (year / 1000) % 10);
    buf[1] = static_cast<char>('0' + (year / 100) % 10);
    buf[2] = static_cast<char>('0' + (year / 10) % 10);
    buf[3] = static_cast<char>('0' + year % 10);
    buf[4] = '-'; put2(5, month); buf[7] = '-'; put2(8, day);
    buf[10] = ' '; put2(11, hour); buf[13] = ':';
    put2(14, min); buf[16] = ':'; put2(17, sec); buf[19] = '\0';
}

// --------------------------------------------------------- fast movement
// Really fast movement, toggleable (default on, comfort cap available):
// high sprint, quick ADS/turn, slide + dash, FOV kick + matched motion
// blur at speed. Speeds m/s (walk 4.5, sprint 9.5 ~34 km/h arcade-fast).
struct FastMovement {
    bool enabled = true;
    bool comfortMode = false;  // caps FOV kick/blur if nauseating
    float walkSpeed = 4.5f;
    float sprintSpeed = 9.5f;
    float adsSpeed = 3.2f;
    float crouchSpeed = 2.6f;
    float slideSpeed = 11.f;
    float dashSpeed = 14.f;
    float dashTime = 0.f;        // remaining dash seconds
    float dashCooldown = 0.f;
    float turnSensitivity = 1.6f;      // responsive touch look
    float adsTurnSensitivity = 0.85f;  // still quick in ADS
    float adsTimeSec = 0.16f;          // snappy ADS (rifle default 0.28)

    bool dashing() const { return dashTime > 0.f; }
    bool tryDash() {
        if (!enabled || dashCooldown > 0.f) return false;
        dashTime = 0.28f;
        dashCooldown = 1.6f;
        return true;
    }
    void update(float dt) {
        dashTime = std::max(0.f, dashTime - dt);
        dashCooldown = std::max(0.f, dashCooldown - dt);
    }
    float speedFor(bool sprinting, bool ads, bool crouched,
                   bool sliding) const {
        if (!enabled) return sprinting ? 6.5f : 4.f;
        if (dashing()) return dashSpeed;
        if (sliding) return slideSpeed;
        if (ads) return adsSpeed;
        if (crouched) return crouchSpeed;
        return sprinting ? sprintSpeed : walkSpeed;
    }
    // FOV kick at speed: +deg over base, capped in comfort mode.
    float fovKick(float speed, bool ads) const {
        if (!enabled || ads) return 0.f;
        float kick = clampf((speed - walkSpeed) * 2.2f, 0.f, 14.f);
        return comfortMode ? std::min(kick, 5.f) : kick;
    }
    // Motion-blur UV matched to speed (feeds CameraFilm/post shader).
    float motionBlurUv(float speed, float fpsRate) const {
        if (!enabled) return 0.f;
        float uv = clampf(speed * 0.0016f * (60.f / std::max(fpsRate, 1.f)),
                          0.f, 0.03f);
        return comfortMode ? uv * 0.4f : uv;
    }
    float lookSensitivity(bool ads) const {
        return ads ? adsTurnSensitivity : turnSensitivity;
    }
};

// One-call FPS state: camera + rifle + tracers, fed by touch/mouse input.
// fire/aim come from touch::Button::Fire / Button::Ads zones.
struct FpsState {
    FpsCamera camera;
    AssaultRifle rifle;
    TracerPool tracers;
    Bodycam bodycam;
    FastMovement fast;
    bool enabled = true;  // false = third person (vehicles etc.)

    // Returns shot event; caller raycasts world/peds, spawns impact FX,
    // then calls addTracer with the hit point (or max-range point).
    ShotEvent update(float dt, float lookYaw, float lookPitch,
                     bool triggerHeld, bool adsHeld, bool sprinting,
                     bool crouched, bool sliding, float moveSpeed,
                     Vec3 feet, float aimSensitivity = 1.f) {
        if (!enabled) return ShotEvent{};
        float sens = aimSensitivity *
                     (fast.enabled ? fast.lookSensitivity(adsHeld) : 1.f);
        camera.look(lookYaw, lookPitch, sens);
        camera.update(dt, adsHeld, sprinting, moveSpeed);
        fast.update(dt);
        rifle.adsTimeSec = fast.enabled ? fast.adsTimeSec
                                        : AssaultRifle::kAdsTimeSec;
        if (bodycam.enabled) {
            camera.fovDeg = adsHeld ? camera.fovDeg
                : bodycam.fovDeg + fast.fovKick(moveSpeed, adsHeld);
            bodycam.update(dt, 0.f, dt > 0.f ? lookYaw / dt : 0.f,
                           moveSpeed, sprinting, true);
        } else if (fast.enabled && !adsHeld) {
            camera.fovDeg += fast.fovKick(moveSpeed, adsHeld) * dt * 4.f;
        }
        Vec3 eye = camera.eyePosition(feet, crouched, sliding);
        Vec3 fwd = camera.forward();
        Vec3 right = camera.right();
        Vec3 up{-fwd.x * std::sin(camera.pitch) * 0.f, 0.f, 1.f};
        // True up = right x forward (z-up world).
        up = {right.y * fwd.z - right.z * fwd.y,
              right.z * fwd.x - right.x * fwd.z,
              right.x * fwd.y - right.y * fwd.x};
        ShotEvent ev = rifle.update(dt, triggerHeld, adsHeld,
                                    moveSpeed > 0.5f, eye, fwd, right, up);
        // Apply recoil kick to camera (player pulls down to compensate).
        camera.pitch = clampf(camera.pitch + rifle.recoilPitch * dt * 6.f,
                              -FpsCamera::kPitchLimit,
                              FpsCamera::kPitchLimit);
        camera.yaw += rifle.recoilYaw * dt * 6.f;
        tracers.update(dt);
        return ev;
    }
    void addTracer(Vec3 muzzleWorld, Vec3 hitPoint) {
        tracers.spawn(muzzleWorld, hitPoint);
    }
};

}  // namespace fps

#endif
