$input a_position, a_normal, a_color0, a_texcoord0, a_texcoord1, a_texcoord2
$output v_color0, v_texcoord0, v_texcoord1, v_fogFactor, v_worldPos, v_viewDepth, v_worldNormal, v_shadowProj0, v_shadowProj1, v_shadowProj2

#include <bgfx_shader.sh>
#include "skin_common.sh"
#include "shadow_vs.sh"
#include "mesh_texcoord.sh"

uniform vec4 u_meshFogConfig;
void main()
{
    vec3 skinnedPosition;
    vec3 skinnedNormal;
    ApplyRigidSkinning(a_position, a_normal, a_texcoord2, skinnedPosition, skinnedNormal);

    vec4 skinnedPosition4 = vec4(skinnedPosition, 1.0);
    gl_Position = mul(u_modelViewProj, skinnedPosition4);
    v_color0 = a_color0;

    vec3 viewPos = mul(u_modelView, skinnedPosition4).xyz;
    vec3 viewNormal = normalize(mul(u_modelView, vec4(skinnedNormal, 0.0)).xyz);

    v_texcoord0 = ResolveTexcoord(0,
        u_meshTexgenMode.y > 0.5 ? a_texcoord1 : a_texcoord0, viewPos, viewNormal);
    v_texcoord1 = ResolveTexcoord(1,
        u_meshTexgenMode.w > 0.5 ? a_texcoord1 : a_texcoord0, viewPos, viewNormal);

    v_worldPos = mul(u_model[0], skinnedPosition4).xyz;
    v_worldNormal = normalize(mul(u_model[0], vec4(skinnedNormal, 0.0)).xyz);
    ComputeShadowProjections(v_worldPos, v_shadowProj0, v_shadowProj1, v_shadowProj2);
    v_viewDepth = -viewPos.z;

    v_fogFactor = 0.0;
    if (u_meshFogConfig.x > 0.5) {
        float dist = u_meshFogConfig.w > 0.0 ? length(viewPos) : abs(viewPos.z);
        float factor = (u_meshFogConfig.z - dist) / max(u_meshFogConfig.z - u_meshFogConfig.y, 1.0e-4);
        v_fogFactor = 1.0 - clamp(factor, 0.0, 1.0);
    }
}
