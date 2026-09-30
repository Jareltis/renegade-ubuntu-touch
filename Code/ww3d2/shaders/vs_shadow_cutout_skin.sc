$input a_position, a_normal, a_color0, a_texcoord0, a_texcoord1, a_texcoord2
$output v_color0, v_texcoord0, v_texcoord1

#include <bgfx_shader.sh>
#include "skin_common.sh"
#include "mesh_texcoord.sh"

uniform mat4 u_shadowMaterialModelView;

void main()
{
    vec3 skinnedPosition;
    vec3 skinnedNormal;
    ApplyRigidSkinning(a_position, a_normal, a_texcoord2, skinnedPosition, skinnedNormal);

    vec4 position = vec4(skinnedPosition, 1.0);
    gl_Position = mul(u_modelViewProj, position);
    v_color0 = a_color0;

    vec3 viewPos = mul(u_shadowMaterialModelView, position).xyz;
    vec3 viewNormal = normalize(mul(u_shadowMaterialModelView, vec4(skinnedNormal, 0.0)).xyz);
    v_texcoord0 = ResolveTexcoord(0,
        u_meshTexgenMode.y > 0.5 ? a_texcoord1 : a_texcoord0, viewPos, viewNormal);
    v_texcoord1 = ResolveTexcoord(1,
        u_meshTexgenMode.w > 0.5 ? a_texcoord1 : a_texcoord0, viewPos, viewNormal);
}
