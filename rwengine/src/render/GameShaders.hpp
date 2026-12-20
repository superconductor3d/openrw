#ifndef _RWENGINE_GAMESHADERS_HPP_
#define _RWENGINE_GAMESHADERS_HPP_

/**
 * @brief collection of shaders to make managing them a little easier.
 */
namespace GameShaders {

/**
 * High Quality Projected-Grid water shader
 */
struct WaterHQ {
    static constexpr char const* VertexShader =
        R"(
            #version 330

            layout(location = 0) in vec2 position;
            out vec2 TexCoords;

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };

            uniform mat4 inverseVP;

            uniform float time;
            uniform vec2 waveParams;
            uniform sampler2D data;

            vec3 waterNormal = vec3(0.0, 0.0, 1.0);

            vec3 planeIntercept( vec3 start, vec3 dir, float height ) {
                float dist = (height - dot(waterNormal, start)) / dot(dir, waterNormal);
                if( dist < 0.0 ) {
                    return start + dir * dist;
                }
                else {
                    // uh oh
                    return vec3(0.0);
                }
            }

            void main() {
                TexCoords = position * vec2(0.5,0.5) + vec2(0.5);

                mat4 vp = projection * view;
                mat4 projector = inverseVP;

                mat3 rot = mat3(view);
                vec3 ray = vec3(-position.x, -position.y, projection[0][0] ) * rot;

                float plane = texture( data, TexCoords ).r;

                vec3 ws = planeIntercept( campos.xyz, ray, plane );

                ws.z = ws.z + (-1.0+(sin(time + (ws.x + ws.y) * waveParams.x)) * waveParams.y);
                TexCoords = ws.xy / 5.0;
                gl_Position = vp * vec4(ws, 1.0);
            })";
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec3 Normal;
            in vec2 TexCoords;
            uniform sampler2D tex;
            out vec4 outColour;
            in vec3 test;
            void main() {
                vec4 c = texture(tex, TexCoords);
                outColour = c;
            })";
};

/**
 * Simple 3D masking shader
 */
struct Mask3D {
    static constexpr char const* VertexShader =
        R"(
            #version 330

            layout(location = 0) in vec3 position;

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };

            out vec3 pp;

            void main() {
                pp = position;
                gl_Position = projection * view * vec4(position, 1.0);
            })";
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec3 pp;
            out vec4 outColour;
            void main() {
                outColour = vec4(pp.z, 0.0, 0.0, 1.0);
            })";
};

struct Sky {
    static constexpr char const* VertexShader =
        R"(
            #version 330

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };

            layout(location = 0) in vec3 position;
            out vec3 Position;

            void main() {
                Position = position;
                vec4 viewsp = projection * mat4(mat3(view)) * vec4(position, 1.0);
                viewsp.z = viewsp.w - 0.000001;
                gl_Position = viewsp;
            })";
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec3 Position;
            uniform vec4 TopColor;
            uniform vec4 BottomColor;
            // Realism v2 atmosphere (set in GameRenderer::renderWorld).
            uniform vec3 SunDirection;  // world, z-up, normalized
            uniform vec4 SunColor;      // rgb tint, a = intensity 0..1
            uniform float Haze;         // 0..1 horizon haze
            out vec4 outColour;
            void main() {
                vec3 dir = normalize(Position);
                float h = clamp(dir.z, 0.0, 1.0);
                // Curved gradient: colour changes fastest near horizon,
                // like real sky / camera footage, not a linear ramp.
                vec3 sky = mix(BottomColor.rgb, TopColor.rgb, pow(h, 0.62));
                // Aerial haze band hugging the horizon.
                float hazeBand = pow(1.0 - h, 6.0) * clamp(Haze, 0.0, 1.0);
                sky = mix(sky, BottomColor.rgb * 1.06 + vec3(0.03), hazeBand * 0.75);
                // Sun: tight disc + wide warm halo (forward scattering).
                float cosang = clamp(dot(dir, normalize(SunDirection)), 0.0, 1.0);
                float disc = smoothstep(0.9993, 0.9997, cosang);
                float halo = pow(cosang, 90.0) * 0.55 + pow(cosang, 8.0) * 0.16;
                sky += SunColor.rgb * SunColor.a * (disc * 2.4 + halo);
                outColour = vec4(sky, 1.0);
            })";
};

struct WorldObject {
    static constexpr char const* VertexShader =
        R"(
            #version 330

            layout(location = 0) in vec3 position;
            layout(location = 1) in vec3 normal;
            layout(location = 2) in vec4 _colour;
            layout(location = 3) in vec2 texCoords;
            out vec3 Normal;
            out vec2 TexCoords;
            out vec4 Colour;
            out vec4 WorldSpace;

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };

            layout(std140) uniform ObjectData {
                mat4 model;
                vec4 colour;
                float diffusefac;
                float ambientfac;
                float visibility;
            };

            void main() {
                Normal = normal;
                TexCoords = texCoords;
                Colour = _colour;
                vec4 worldspace = model * vec4(position, 1.0);
                vec4 viewspace = view * worldspace;
                gl_Position = projection * viewspace;

                WorldSpace = vec4(worldspace.xyz, length(worldspace.xyz - campos.xyz));
            })";
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec3 Normal;
            in vec2 TexCoords;
            in vec4 Colour;
            in vec4 WorldSpace;
            uniform sampler2D tex;
            out vec4 fragOut;

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };

            layout(std140) uniform ObjectData {
                mat4 model;
                vec4 colour;
                float diffusefac;
                float ambientfac;
                float visibility;
            };

            float alphaThreshold = (1.0/255.0);

            // Realism v2 lighting (set in GameRenderer::renderWorld).
            uniform vec3 SunDirectionW;
            uniform vec4 SunColorW;   // rgb tint, a = intensity
            uniform float Wetness;    // 0 dry .. 1 soaked
            uniform float ContactAO;  // contact-darkening strength

            void main() {
                vec4 diffuse = Colour;
                diffuse *= colour;
                diffuse *= texture(tex, TexCoords);
                if(diffuse.a <= alphaThreshold) discard;
                vec3 n = normalize(Normal);
                // Hemisphere ambient: sky light from above, ground bounce
                // from below -- the single biggest "real footage" cue
                // vs flat ambient.
                float hemi = n.z * 0.5 + 0.5;
                vec3 amb = ambient.rgb * ambientfac *
                           mix(vec3(0.55, 0.50, 0.45), vec3(1.08, 1.10, 1.15), hemi);
                // Wrap diffuse sun (soft terminator like skin/foliage/
                // painted metal in daylight, not a hard CG edge).
                float ndl = clamp((dot(n, normalize(SunDirectionW)) + 0.45) / 1.45,
                                  0.0, 1.0);
                vec3 sun = SunColorW.rgb * SunColorW.a * ndl * diffusefac * 0.55;
                vec3 rgb = diffuse.rgb * (amb + sun + dynamic.rgb * 0.35);
                // Contact darkening: downward/occluded faces and low
                // geometry sit darker, grounding objects (cheap AO).
                float contact = 1.0 - clamp(ContactAO, 0.0, 0.8) *
                    clamp(0.55 - n.z * 0.5, 0.0, 1.0) * 0.55;
                rgb *= contact;
                // Wet reflections approximation: upward faces mirror sky
                // tint + a sun glint streak; strength from Wetness model.
                vec3 viewDir = normalize(campos.xyz - WorldSpace.xyz);
                float fres = pow(1.0 - clamp(dot(n, viewDir), 0.0, 1.0), 3.0);
                float upFace = clamp(n.z, 0.0, 1.0);
                vec3 halfV = normalize(viewDir + normalize(SunDirectionW));
                float glint = pow(clamp(dot(n, halfV), 0.0, 1.0), 90.0);
                float wet = clamp(Wetness, 0.0, 1.0);
                rgb += wet * upFace * (fogColor.rgb * 0.28 * (0.35 + fres) +
                                       SunColorW.rgb * glint * SunColorW.a * 1.4);
                rgb *= 1.0 - wet * upFace * 0.18;  // wet surfaces darken
                // Exponential fog with height falloff (aerial perspective):
                // distance fades to fog colour, low ground fades first.
                float dist = WorldSpace.w;
                float fogLin = 1.0 - clamp((fogEnd - dist) /
                                           max(fogEnd - fogStart, 1.0), 0.0, 1.0);
                float heightBoost = clamp(1.15 - WorldSpace.z * 0.004, 0.75, 1.15);
                float fog = clamp(1.0 - exp(-fogLin * fogLin * 2.6 * heightBoost),
                                  0.0, 1.0);
                fragOut = vec4(mix(rgb, fogColor.rgb, fog), diffuse.a);
            })";
};

/** @brief Particle effect shaders, uses WorldObject::VertexShader */
struct Particle {
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec3 Normal;
            in vec2 TexCoords;
            in vec4 Colour;
            uniform sampler2D tex;
            out vec4 outColour;

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };

            layout(std140) uniform ObjectData {
                mat4 model;
                vec4 colour;
                float diffusefac;
                float ambientfac;
                float visibility;
            };

            #define ALPHA_DISCARD_THRESHOLD 0.01

            void main() {
                vec4 c = texture(tex, TexCoords);
                c.a = clamp(0, length(c.rgb/length(vec3(1,1,1))), 1);
                if(c.a <= ALPHA_DISCARD_THRESHOLD) discard;
                float fogZ = (gl_FragCoord.z / gl_FragCoord.w);
                float fogfac = clamp( (fogStart-fogZ)/(fogEnd-fogStart), 0.0, 1.0 );
                vec4 tint = vec4(colour.rgb, visibility);
                outColour = c * tint;
            })";
};

/**
 * @brief The ScreenSpaceRect shader
 *
 * Used to draw black bars, splash screens, fading etc.
 */
struct ScreenSpaceRect {
    static constexpr char const* VertexShader =
        R"(
            #version 330

            layout(location = 0) in vec2 position;
            out vec2 TexCoords;
            out vec4 Colour;
            uniform vec2 size;
            uniform vec2 offset;

            void main() {
                TexCoords = position * vec2(0.5,-0.5) + vec2(0.5);
                gl_Position = vec4(offset + position * size, 0.0, 1.0);
            })";
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec2 TexCoords;
            in vec4 Colour;
            uniform vec4 colour;
            uniform sampler2D tex;
            out vec4 outColour;

            void main() {
                vec4 c = texture(tex, TexCoords);
                // Set colour to 0, 0, 0, 1 for textured mode.
                outColour = vec4(colour.rgb + c.rgb, colour.a * c.a);
            })";
};


/**
 * Face/skin shader (realism v2 face pipeline). Use for head/skin
 * materials once ObjectRenderer tags them; mask texture convention
 * from tools/ai_realism/enhance_faces.py assets:
 *   mask.r = skin, mask.g = eyes, mask.b = teeth
 * detailNormal = generated pore/wrinkle detail normal map.
 * Vertex shader: WorldObject::VertexShader.
 */
struct Face {
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec3 Normal;
            in vec2 TexCoords;
            in vec4 Colour;
            in vec4 WorldSpace;
            uniform sampler2D tex;
            uniform sampler2D detailNormal;
            uniform sampler2D faceMask;
            out vec4 fragOut;

            layout(std140) uniform SceneData {
                mat4 projection;
                mat4 view;
                vec4 ambient;
                vec4 dynamic;
                vec4 fogColor;
                vec4 campos;
                float fogStart;
                float fogEnd;
            };
            layout(std140) uniform ObjectData {
                mat4 model;
                vec4 colour;
                float diffusefac;
                float ambientfac;
                float visibility;
            };

            uniform vec3 SunDirectionW;
            uniform vec4 SunColorW;
            uniform float SssWrap;       // subsurface wrap amount
            uniform float SssWarmth;     // red bleed in wrap zone
            uniform float SkinSpecular;  // oiliness sheen
            uniform float PoreDetail;    // detail-normal strength (LOD'd CPU-side)
            uniform float EyeWetness;
            uniform float Catchlight;
            uniform float TeethWhiteness; // capped < 1: ivory, not CG white

            void main() {
                vec4 albedo = texture(tex, TexCoords) * colour;
                if (albedo.a <= 1.0 / 255.0) discard;
                vec3 mask = texture(faceMask, TexCoords).rgb;
                // Detail normal perturbs shading normal (pores/wrinkles);
                // tangent frame approximated from screen derivatives.
                vec3 dn = texture(detailNormal, TexCoords).rgb * 2.0 - 1.0;
                vec3 n = normalize(Normal + (dn.x * dFdx(Normal) +
                                             dn.y * dFdy(Normal)) * PoreDetail * 8.0 +
                                   dn.xy * PoreDetail * 0.18);
                vec3 sunDir = normalize(SunDirectionW);
                vec3 viewDir = normalize(campos.xyz - WorldSpace.xyz);
                // Skin SSS approximation: wrap diffuse + warm bleed where
                // light wraps the terminator (ears/nose/cheeks glow).
                float wrap = clamp((dot(n, sunDir) + SssWrap) / (1.0 + SssWrap),
                                   0.0, 1.0);
                float bleed = pow(clamp(1.0 - abs(dot(n, sunDir)), 0.0, 1.0), 2.0);
                vec3 sss = vec3(1.0, 0.45, 0.32) * bleed * SssWarmth * mask.r;
                vec3 hemi = ambient.rgb * ambientfac *
                            mix(vec3(0.55, 0.50, 0.45), vec3(1.08, 1.10, 1.15),
                                n.z * 0.5 + 0.5);
                vec3 rgb = albedo.rgb * (hemi + SunColorW.rgb * SunColorW.a *
                                         wrap * 0.6 + sss * SunColorW.a);
                // Specular: skin sheen (broad), eyes wet gloss + catchlight
                // (tight), teeth enamel gloss. One Blinn term, masked.
                vec3 halfV = normalize(viewDir + sunDir);
                float ndh = clamp(dot(n, halfV), 0.0, 1.0);
                float spec = pow(ndh, 42.0) * SkinSpecular * mask.r
                           + pow(ndh, 220.0) * EyeWetness * mask.g
                           + pow(ndh, 90.0) * 0.45 * mask.b;
                rgb += SunColorW.rgb * spec * SunColorW.a;
                rgb += vec3(1.0) * pow(ndh, 600.0) * Catchlight * mask.g;
                // Teeth: pull toward ivory cap, never blow to pure white.
                rgb = mix(rgb, rgb * TeethWhiteness + vec3(0.06, 0.055, 0.04),
                          mask.b * 0.6);
                float fog = 1.0 - clamp((fogEnd - WorldSpace.w) /
                                        max(fogEnd - fogStart, 1.0), 0.0, 1.0);
                fragOut = vec4(mix(rgb, fogColor.rgb, fog * fog), albedo.a);
            })";
};

struct DefaultPostProcess {
    static constexpr char const* VertexShader =
        R"(
            #version 330

            layout(location = 0) in vec2 position;
            out vec2 TexCoords;
            void main() {
                TexCoords = position * vec2(0.5,0.5) + vec2(0.5);
                gl_Position = vec4(position, 0.0, 1.0);
            })";
    // Realism v2 "real life video" film pass. Uniforms driven by
    // realism:: model in RealismV2.hpp via GameRenderer. Tap budgets
    // come from touch::PerfScaler render scale (mobile protection):
    // grade/exposure/grain are cheap and always on; blur taps scale.
    static constexpr char const* FragmentShader =
        R"(
            #version 330

            in vec2 TexCoords;
            uniform sampler2D colour;
            uniform sampler2D data;
            uniform vec2 resolution;
            uniform float realismIntensity; // 0 = original, 1 = full film look
            uniform float timeSec;
            uniform float exposure;      // auto-exposure x grade exposure
            uniform float contrast;
            uniform float saturation;
            uniform float vibrance;
            uniform float temperature;   // -1 cool .. +1 warm
            uniform float tint;          // -1 green .. +1 magenta
            uniform float lift;          // film shadow lift
            uniform float grainAmt;
            uniform float vignetteAmt;
            uniform vec2 cameraVelocity; // UV/frame, motion-blur direction
            uniform float motionBlurTaps;
            uniform float dofStrength;   // 0 off .. 1 full (screen-space approx)
            uniform float dofTaps;
            uniform float lensDistortion;
            uniform float chromaticAberration; // texels at edge
            uniform float fxaaAmt;   // 0 off .. 1 full FXAA (quality fix)

            out vec4 outColour;

            vec3 aces(vec3 x) {
                return clamp((x * (2.51 * x + 0.03)) /
                                 (x * (2.43 * x + 0.59) + 0.14),
                             0.0, 1.0);
            }
            float hash(vec2 p) {
                return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
            }
            vec3 sampleCA(vec2 uv, vec2 texel) {
                // Subtle lateral chromatic aberration, grows to edges.
                vec2 d = uv - vec2(0.5);
                vec2 off = d * chromaticAberration * texel * 2.0;
                return vec3(texture(colour, clamp(uv + off, 0.001, 0.999)).r,
                            texture(colour, uv).g,
                            texture(colour, clamp(uv - off, 0.001, 0.999)).b);
            }

            // FXAA (quality fix: was no AA at all, jagged edges).
            // Luma edge detect, blend along edge direction.
            vec3 fxaa(vec2 uv, vec2 texel) {
                vec3 rgbNW = texture(colour, uv + vec2(-1.0,-1.0)*texel).rgb;
                vec3 rgbNE = texture(colour, uv + vec2( 1.0,-1.0)*texel).rgb;
                vec3 rgbSW = texture(colour, uv + vec2(-1.0, 1.0)*texel).rgb;
                vec3 rgbSE = texture(colour, uv + vec2( 1.0, 1.0)*texel).rgb;
                vec3 rgbM  = texture(colour, uv).rgb;
                vec3 lumaW = vec3(0.299, 0.587, 0.114);
                float lNW = dot(rgbNW, lumaW), lNE = dot(rgbNE, lumaW);
                float lSW = dot(rgbSW, lumaW), lSE = dot(rgbSE, lumaW);
                float lM  = dot(rgbM, lumaW);
                float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
                float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
                if (lMax - lMin < max(0.0312, lMax * 0.125)) return rgbM;
                vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)),
                                 ((lNW + lSW) - (lNE + lSE)));
                float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125,
                                      0.0078125);
                float rcp = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
                dir = clamp(dir * rcp, vec2(-8.0), vec2(8.0)) * texel;
                vec3 a = 0.5 * (texture(colour, uv + dir * (1.0/3.0 - 0.5)).rgb +
                                texture(colour, uv + dir * (2.0/3.0 - 0.5)).rgb);
                vec3 b = a * 0.5 + 0.25 *
                    (texture(colour, uv + dir * -0.5).rgb +
                     texture(colour, uv + dir *  0.5).rgb);
                float lB = dot(b, lumaW);
                return (lB < lMin || lB > lMax) ? a : b;
            }

            void main() {
                vec2 texel = 1.0 / max(resolution, vec2(1.0));
                vec4 orig = texture(colour, TexCoords);
                // Lens distortion (subtle barrel, phone/wide-lens feel).
                vec2 d = TexCoords - vec2(0.5);
                float r2 = dot(d, d);
                vec2 uv = vec2(0.5) + d * (1.0 + lensDistortion * r2);
                uv = clamp(uv, 0.001, 0.999);

                // Motion blur approximation: directional taps along the
                // camera's screen velocity (180-degree shutter model in
                // RealismV2::CameraFilm). No per-object velocity buffer,
                // so fast objects blur with the camera, not themselves.
                vec3 rgb = sampleCA(uv, texel);
                int mbTaps = int(clamp(motionBlurTaps, 0.0, 8.0));
                if (mbTaps > 1 && length(cameraVelocity) > 0.0004) {
                    vec3 acc = rgb;
                    for (int i = 1; i < 8; ++i) {
                        if (i >= mbTaps) break;
                        float t = float(i) / float(mbTaps - 1) - 0.5;
                        acc += sampleCA(clamp(uv + cameraVelocity * t,
                                              0.001, 0.999), texel);
                    }
                    rgb = acc / float(mbTaps);
                }

                // Depth of field approximation (no depth buffer reaches
                // post yet): foreground bottom + far edges soften, centre
                // (subject) stays sharp. Screen-space, labelled approx.
                int dfTaps = int(clamp(dofTaps, 0.0, 8.0));
                if (dfTaps > 0 && dofStrength > 0.01) {
                    float coc = clamp(smoothstep(0.62, 1.0, length(d) * 1.6) * 0.7 +
                                      smoothstep(0.78, 1.0, 1.0 - TexCoords.y) * 0.6,
                                      0.0, 1.0) * dofStrength;
                    if (coc > 0.02) {
                        vec2 rad = texel * (2.0 + coc * 9.0);
                        vec3 blur = vec3(0.0);
                        for (int i = 0; i < 8; ++i) {
                            if (i >= dfTaps) break;
                            float a = float(i) * 2.39996; // golden-angle spiral
                            blur += texture(colour, clamp(uv + vec2(cos(a), sin(a)) *
                                            rad * (0.4 + 0.6 * float(i) / 7.0),
                                            0.001, 0.999)).rgb;
                        }
                        rgb = mix(rgb, blur / float(dfTaps), coc * 0.85);
                    }
                }

                // FXAA edge smoothing (samples raw colour; approx vs
                // blurred rgb is fine and keeps edges clean).
                if (fxaaAmt > 0.01) {
                    rgb = mix(rgb, fxaa(uv, texel), clamp(fxaaAmt, 0.0, 1.0));
                }

                // Unsharp detail recovery (v1).
                vec3 blur4 = texture(colour, uv + vec2(texel.x, 0.0)).rgb
                           + texture(colour, uv - vec2(texel.x, 0.0)).rgb
                           + texture(colour, uv + vec2(0.0, texel.y)).rgb
                           + texture(colour, uv - vec2(0.0, texel.y)).rgb;
                rgb += (rgb - blur4 * 0.25) * 0.45;

                // Auto exposure + white balance, then grade.
                rgb *= max(exposure, 0.05);
                rgb.r *= 1.0 + temperature * 0.10;
                rgb.b *= 1.0 - temperature * 0.10;
                rgb.g *= 1.0 - tint * 0.05;
                rgb = rgb * (1.0 - lift) + lift;               // film blacks
                rgb = (rgb - 0.42) * contrast + 0.42;          // contrast
                float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
                float vib = saturation * (1.0 + vibrance *
                            (1.0 - abs(clamp(luma, 0.0, 1.0) - 0.5) * 2.0));
                rgb = mix(vec3(luma), rgb, vib);
                rgb = aces(max(rgb, vec3(0.0)) * 1.10);

                // Film grain: luma-weighted, 24 fps cadence like footage,
                // never on pure black/white (temporal stability).
                float frame = floor(timeSec * 24.0);
                float g = hash(TexCoords * resolution + frame * 17.0) - 0.5;
                float gl = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
                rgb += g * grainAmt * (1.0 - abs(gl - 0.5) * 1.6);

                // Vignette.
                rgb *= 1.0 - vignetteAmt * smoothstep(0.55, 0.98, length(d) * 1.35);
                outColour = vec4(mix(orig.rgb, clamp(rgb, 0.0, 1.0),
                                     clamp(realismIntensity, 0.0, 1.0)),
                                 orig.a);
            })";
};
}  // namespace GameShaders

#endif
