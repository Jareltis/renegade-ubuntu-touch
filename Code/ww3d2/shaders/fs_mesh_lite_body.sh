// ubuntu-touch: the pixel half of the light mesh programs (fs_mesh_lite.sc, and fs_mesh_lite_opaque.sc
// without the alpha test). The colour comes lit from the vertex shader (mesh_vs_lite.sh); here only
// the two texture stages, the alpha test and fog, with the same arithmetic as fs_mesh_body.sh. Draws
// that receive shadows or use bump mapping (BUMPENVMAP, BUMPENVMAPLUMINANCE, DOTPRODUCT3 in stage 0)
// keep the full programs (BgfxRenderer::Get_Mesh_Program).
#include <bgfx_shader.sh>
#include "mesh_common.sh"

SAMPLER2D(s_texColor0, 0);
SAMPLER2D(s_texColor1, 1);

// as in fs_mesh_body.sh
uniform vec4 u_meshFragConfig;
uniform vec4 u_meshFragConfig2;
uniform vec4 u_meshFogColor;

void main()
{
    float stage0Op = u_meshFragConfig.x;
    vec4 tex0 = vec4_splat(1.0);
    if (stage0Op > 0.5 || u_meshFragConfig.w > 0.5) {
        tex0 = texture2D(s_texColor0, v_texcoord0);
    }
    vec4 tex1 = vec4_splat(1.0);
    if (u_meshFragConfig.y > 0.5 || u_meshFragConfig2.x > 0.5) {
        tex1 = texture2D(s_texColor1, v_texcoord1);
    }

#ifndef GGC_MESH_NO_ALPHA_TEST
    float finalAlpha = ApplyAlphaOp(u_meshFragConfig2.x,
        ApplyAlphaOp(u_meshFragConfig.w, v_color0.a, tex0), tex1);
    if (AlphaTestFails(finalAlpha, u_meshFragConfig.z, u_meshFragConfig2.z)) {
        discard;
    }
#endif

    vec4 current = v_color0;
    current.rgb = ApplyColorOp(stage0Op, current, tex0);
    current.a = ApplyAlphaOp(u_meshFragConfig.w, current.a, tex0);
    current = vec4(
        ApplyColorOp(u_meshFragConfig.y, current, tex1),
        ApplyAlphaOp(u_meshFragConfig2.x, current.a, tex1));

    ApplyFog(current.rgb, u_meshFragConfig2.y, v_fogFactor, u_meshFogColor.rgb);
    gl_FragColor = current;
}
