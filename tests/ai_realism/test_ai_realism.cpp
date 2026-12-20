// Standalone tests: g++ -std=c++17 -I rwengine/src tests/ai_realism/test_ai_realism.cpp -o /tmp/t && /tmp/t
#include <cassert>
#include <cstdio>
#include "render/ProceduralScatter.hpp"
#include "core/TouchControls.hpp"
#include "render/RealismV2.hpp"
#include "render/FaceRealism.hpp"
#include "core/FpsMode.hpp"
#include "render/Quality.hpp"
#include <cstring>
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

    // ---- FPS + assault rifle ----
    using namespace fps;
    FpsCamera cam; cam.look(0.f, 0.f);
    assert(cam.forward().y > 0.99f);                    // yaw0 faces north
    cam.look(0.f, 10.f); assert(cam.pitch <= FpsCamera::kPitchLimit);
    cam.look(0.f, -20.f); assert(cam.pitch >= -FpsCamera::kPitchLimit);
    FpsCamera fov; for(int i=0;i<120;i++) fov.update(0.016f,true,false,0.f);
    assert(fov.fovDeg < 55.f);                          // ADS zoom
    FpsCamera fov2; for(int i=0;i<120;i++) fov2.update(0.016f,false,true,9.f);
    assert(fov2.fovDeg > 78.f);                         // sprint widen
    assert(raySphere({0,0,0},{0,1,0},{{0,10,0},1.f}) > 8.9f);
    assert(raySphere({0,0,0},{0,1,0},{{5,10,0},1.f}) < 0.f);
    assert(rayAabb({0,0,0},{0,1,0},{{-1,9,-1},{1,11,1}}) > 8.9f);
    assert(rayAabb({0,0,0},{0,1,0},{{5,9,-1},{7,11,1}}) < 0.f);
    AssaultRifle rifle;
    int shots=0;
    for(int i=0;i<60;i++){ auto ev=rifle.update(0.016f,true,false,false,{0,0,1.6f},{0,1,0},{1,0,0},{0,0,1}); if(ev.fired) shots++; }
    assert(shots>=10 && shots<=14);                     // ~750rpm auto
    assert(rifle.mag==30-shots && rifle.muzzleFlashVisible()==(rifle.flashLeft>0));
    assert(rifle.damageAt(10.f,false)==34.f);
    assert(rifle.damageAt(100.f,false)==18.f);
    assert(rifle.damageAt(10.f,true)>50.f);             // headshot
    AssaultRifle adsR; for(int i=0;i<60;i++) adsR.update(0.016f,false,true,false,{0,0,0},{0,1,0},{1,0,0},{0,0,1});
    assert(adsR.adsBlend>0.95f && adsR.spreadRad(false)<0.003f);
    assert(AssaultRifle().spreadRad(false)>0.03f);      // hip wide
    AssaultRifle rel; rel.mag=5; rel.startReload();
    for(int i=0;i<200;i++) rel.update(0.016f,false,false,false,{0,0,0},{0,1,0},{1,0,0},{0,0,1});
    assert(rel.mag==30 && rel.reserve==65);             // reload refills
    AssaultRifle empty; empty.mag=0; empty.reserve=0;
    auto dry=empty.update(0.016f,true,false,false,{0,0,0},{0,1,0},{1,0,0},{0,0,1});
    assert(dry.dryFire && !dry.fired);
    auto model=assaultRifleModel();
    assert(model.size()>=14);
    bool hasMag=false,hasBarrel=false;
    for(auto&b:model){ if(!std::strcmp(b.part,"magazine"))hasMag=true; if(!std::strcmp(b.part,"barrel"))hasBarrel=true; }
    assert(hasMag&&hasBarrel);
    auto hipPose=viewmodelPose(0.f,false,-1.f,0.f);
    auto adsPose=viewmodelPose(1.f,false,-1.f,0.f);
    assert(hipPose.offset.x>0.1f && adsPose.offset.x==0.f);
    assert(adsPose.offset.z==-0.09f);                   // sights on eye line
    auto sprintPose=viewmodelPose(0.f,true,-1.f,0.f);
    assert(sprintPose.yawDeg<hipPose.yawDeg-10.f);
    TracerPool tp; tp.spawn({0,0,0},{0,50,0}); assert(tp.tracers.size()==1);
    tp.update(0.1f); assert(tp.tracers.empty());
    assert(crosshairGapPx(0.035f,75.f,1080.f)>crosshairGapPx(0.0015f,50.f,1080.f));
    // ---- Bodycam wide POV ----
    Bodycam bc;
    assert(bc.fovDeg>=110.f && bc.chestHeight<1.62f);
    assert(bc.lensDistortion<0.f);                      // fisheye barrel
    for(int i=0;i<60;i++) bc.update(0.016f,1.f,0.f,7.f,true,true);
    assert(bc.rollDeg<-2.f);                            // tilt into strafe
    auto bcPose=bc.viewmodel(0.f,false,-1.f,0.f);
    assert(bcPose.offset.z<hipPose.offset.z);           // rifle low in frame
    assert(bc.recDotVisible(0.1f) && !bc.recDotVisible(1.0f));
    bc.hudOverlay=false; assert(!bc.recDotVisible(0.1f));
    char ts[32]; formatTimestamp(ts,sizeof(ts),2026,12,20,4,12,34);
    assert(!std::strcmp(ts,"2026-12-20 04:12:34"));
    bc.onLand(6.f); assert(bc.jolt>0.05f);
    // ---- Fast movement ----
    FastMovement fm;
    assert(fm.speedFor(true,false,false,false)>9.f);    // high sprint
    assert(fm.speedFor(false,true,false,false)<fm.walkSpeed);
    assert(fm.tryDash() && fm.dashing());
    assert(fm.speedFor(false,false,false,false)==fm.dashSpeed);
    assert(!fm.tryDash());                              // cooldown
    for(int i=0;i<200;i++) fm.update(0.016f);
    assert(!fm.dashing() && fm.tryDash());
    assert(fm.fovKick(11.f,false)>8.f && fm.fovKick(11.f,true)==0.f);
    fm.comfortMode=true; assert(fm.fovKick(14.f,false)<=5.f);
    assert(fm.motionBlurUv(11.f,60.f)>fm.motionBlurUv(4.f,60.f));
    assert(fm.lookSensitivity(false)>1.4f && fm.adsTimeSec<0.2f);
    FpsState state;
    auto sev=state.update(0.016f,0.f,0.f,true,false,true,false,false,9.5f,{0,0,0});
    assert(sev.fired && state.camera.fovDeg>110.f);     // bodycam wide+fast
    // ---- Quality ----
    using namespace quality;
    auto hi=settingsFor(Preset::High), lo=settingsFor(Preset::Low);
    assert(hi.anisotropy>=8.f && hi.fxaa==1.f && hi.drawDistanceFactor>2.f);
    assert(lo.renderScale<hi.renderScale && lo.scatterDensity<hi.scatterDensity);
    assert(clampAnisotropy(16.f,8.f)==8.f && clampAnisotropy(8.f,0.f)==1.f);
    assert(effectiveDrawDistance(100.f,hi)>200.f);
    assert(lodSwapDistance(100.f,hi)>100.f);
    int ow,oh; framebufferSize(1920,1080,lo,ow,oh); assert(ow<1920&&ow>=320);
    AutoQuality aq;
    for(int i=0;i<600;i++) aq.sample(40.f,0.016f);
    assert(aq.preset==Preset::Low);                     // steps down
    for(int i=0;i<1200;i++) aq.sample(8.f,0.016f);
    assert(aq.preset==Preset::High);                    // recovers, capped
    std::printf("ALL TESTS PASS (chunk=%zu streamed=%zu)\n",
                a.size(), streamed.size());
    return 0;
}
