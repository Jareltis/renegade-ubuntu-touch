// The mesh fragment shader (fs_mesh.sc, and fs_mesh_opaque.sc without the alpha test): lighting per
// pixel and shadow receiving. ubuntu-touch: draws that need neither go to the light programs
// (fs_mesh_lite_body.sh, vertex lighting as in the original D3D8 game).
#include <bgfx_shader.sh>
#include "mesh_common.sh"
#include "mesh_lighting.sh"
#include "shadow_common.sh"

SAMPLER2D(s_texColor0, 0);
SAMPLER2D(s_texColor1, 1);

// u_meshFragConfig.x = stage0ColorOp
// u_meshFragConfig.y = stage1ColorOp
// u_meshFragConfig.z = alphaTestRef (-1 = disabled)
// u_meshFragConfig.w = stage0AlphaOp
uniform vec4 u_meshFragConfig;

// u_meshFragConfig2.x = stage1AlphaOp
// u_meshFragConfig2.y = fogMode (0=none, 1=enable, 2=scale_fragment, 3=white)
uniform vec4 u_meshFragConfig2;

uniform vec4 u_meshFogColor;

// Lighting uniforms: mesh_lighting.sh

// Bump env map uniforms
// u_meshBumpEnvMat = (mat00, mat01, mat10, mat11)
// u_meshBumpEnvLum = (lumScale, lumOffset, 0, 0)
uniform vec4 u_meshBumpEnvMat;
uniform vec4 u_meshBumpEnvLum;

void main()
{
    vec4 current;
    float initialAlpha = ResolveMaterialAlpha(u_meshLitConfig, u_meshMaterialDiffuse.a, v_color0.a);

    // ubuntu-touch: the textures first. The alpha needs only them and the vertex or material alpha
    // (never the lighting or the colour), so the alpha test drops a pixel before any lighting or
    // colour work is done for it: alpha-tested fences and wire near the camera were most of a frame.
    float stage0Op = u_meshFragConfig.x;
    vec4 tex0 = vec4_splat(1.0);
    if (stage0Op > 0.5 || u_meshFragConfig.w > 0.5) {
        tex0 = texture2D(s_texColor0, v_texcoord0);
    }
    GGC_HIGHP vec2 stage1_uv = ResolveBumpTexcoord(stage0Op, v_texcoord1, tex0, u_meshBumpEnvMat);
    vec4 tex1 = vec4_splat(1.0);
    if (u_meshFragConfig.y > 0.5 || u_meshFragConfig2.x > 0.5) {
        tex1 = texture2D(s_texColor1, stage1_uv);
    }

#ifndef GGC_MESH_NO_ALPHA_TEST
    float finalAlpha = ApplyAlphaOp(u_meshFragConfig2.x,
        ApplyStage0Alpha(stage0Op, u_meshFragConfig.w, initialAlpha, tex0), tex1);
    if (AlphaTestFails(finalAlpha, u_meshFragConfig.z, u_meshFragConfig2.z)) {
        discard;
    }
#endif

    // unlit, emissive only or lit per pixel (mesh_lighting.sh); its alpha is initialAlpha
    current = ComputeMaterialColor(v_worldNormal, v_worldPos, v_color0);

    if (stage0Op > 8.5 && stage0Op < 10.5) {
        // BUMPENVMAP or BUMPENVMAPLUMINANCE
        if (stage0Op > 9.5) {
            // BUMPENVMAPLUMINANCE: modulate by luminance from alpha channel
            float lum = tex0.a * u_meshBumpEnvLum.x + u_meshBumpEnvLum.y;
            current.rgb *= clamp(lum, 0.0, 1.0);
        }
        // Stage 0 passes through current unchanged (bump doesn't produce color)
    } else if (stage0Op > 10.5 && stage0Op < 11.5) {
        // DOTPRODUCT3: per-pixel dot product between texture normal and current color
        vec3 t = tex0.rgb * 2.0 - 1.0;
        vec3 c = current.rgb * 2.0 - 1.0;
        float dp3 = clamp(dot(t, c), 0.0, 1.0);
        current = vec4(dp3, dp3, dp3, current.a);
    } else {
        // Standard stage 0 color op
        current.rgb = ApplyColorOp(stage0Op, current, tex0);
    }
    current.a = ApplyStage0Alpha(stage0Op, u_meshFragConfig.w, current.a, tex0);

    current = vec4(
        ApplyColorOp(u_meshFragConfig.y, current, tex1),
        ApplyAlphaOp(u_meshFragConfig2.x, current.a, tex1));

    // Apply shadow attenuation, with optional debug visualization.
    highp vec4 shadowInfo = EvaluateShadowReceiver(v_shadowProj0, v_shadowProj1, v_shadowProj2,
        v_worldNormal, v_viewDepth);
    if (u_shadowReceiverDebug.w > 0.0) {
        // Diagnostic mode. shadowInfo.w = state code:
        //   0 = shadow receive disabled, 1 = beyond cascades, 2 = atlas-out, 3 = success.
        // For the success path, shadowInfo carries:
        //   .x = sampledDepth (atlas)   .y = biasedReceiverDepth   .z = unbiasedReceiverDepth
        if (shadowInfo.w < 0.5) {
            current.rgb = vec3(1.0, 0.0, 0.0);
        } else if (shadowInfo.w < 1.5) {
            current.rgb = vec3(1.0, 0.5, 0.0);
        } else if (shadowInfo.w < 2.5) {
            current.rgb = vec3(1.0, 0.0, 1.0);
        } else {
            highp float sampledDepth = shadowInfo.x;
            highp float biasedReceiver = shadowInfo.y;
            highp float unbiasedReceiver = shadowInfo.z;
            // Compare both the biased and unbiased receiver depth against the atlas:
            //   biased shadowed    -> step(sampledDepth, biasedReceiver) > 0.5
            //   unbiased shadowed  -> step(sampledDepth, unbiasedReceiver) > 0.5
            // RED   = currently shadowed (both fail) -> what we want for casters
            // GREEN = bias is hiding the shadow (unbiased shadowed but biased lit)
            // BLUE  = lit (no caster at this UV)
            // YELLOW = special: receiver depth is suspiciously close to 0 (likely
            //         indicates light-source distance miscomputation).
            highp float biasedShadowed = step(sampledDepth + 1.0e-5, biasedReceiver);
            highp float unbiasedShadowed = step(sampledDepth + 1.0e-5, unbiasedReceiver);
            highp float receiverNearZero = step(unbiasedReceiver, 0.02);
            highp vec3 dbg = vec3(0.0, 0.0, 1.0); // default lit = blue
            if (biasedShadowed > 0.5) {
                dbg = vec3(1.0, 0.0, 0.0); // currently shadowed = red
            } else if (unbiasedShadowed > 0.5) {
                dbg = vec3(0.0, 1.0, 0.0); // bias hides shadow = green
            }
            if (receiverNearZero > 0.5) {
                dbg = mix(dbg, vec3(1.0, 1.0, 0.0), 0.6); // overlay yellow when receiver~0
            }
            current.rgb = dbg;
        }
    } else {
        current.rgb *= shadowInfo.x;
        ApplyFog(current.rgb, u_meshFragConfig2.y, v_fogFactor, u_meshFogColor.rgb);
    }


    gl_FragColor = current;
}
