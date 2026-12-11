$input v_color0, v_texcoord0, v_texcoord1

#include <bgfx_shader.sh>
#include "mesh_common.sh"

SAMPLER2D(s_texColor0, 0);
SAMPLER2D(s_texColor1, 1);

uniform vec4 u_meshFragConfig;
uniform vec4 u_meshFragConfig2;
uniform vec4 u_meshLitConfig;
uniform vec4 u_meshMaterialDiffuse;
uniform vec4 u_meshBumpEnvMat;

void main()
{
    float current_alpha = ResolveMaterialAlpha(u_meshLitConfig, u_meshMaterialDiffuse.a, v_color0.a);
    float stage0_op = u_meshFragConfig.x;
    bool needs_bump = stage0_op > 8.5 && stage0_op < 10.5 && u_meshFragConfig2.x > 0.5;
    vec4 tex0 = vec4_splat(1.0);
    vec4 tex1 = vec4_splat(1.0);
    if (u_meshFragConfig.w > 0.5 || needs_bump) {
        tex0 = texture2D(s_texColor0, v_texcoord0);
    }
    if (u_meshFragConfig2.x > 0.5) {
        GGC_HIGHP vec2 stage1_uv = ResolveBumpTexcoord(stage0_op, v_texcoord1, tex0, u_meshBumpEnvMat);
        tex1 = texture2D(s_texColor1, stage1_uv);
    }

    current_alpha = ApplyStage0Alpha(stage0_op, u_meshFragConfig.w, current_alpha, tex0);
    current_alpha = ApplyAlphaOp(u_meshFragConfig2.x, current_alpha, tex1);

    if (AlphaTestFails(current_alpha, u_meshFragConfig.z, u_meshFragConfig2.z)) {
        discard;
    }

    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
}
