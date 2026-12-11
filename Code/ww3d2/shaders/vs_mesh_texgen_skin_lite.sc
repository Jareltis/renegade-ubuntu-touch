$input a_position, a_normal, a_color0, a_texcoord0, a_texcoord1, a_texcoord2
$output v_color0, v_texcoord0, v_texcoord1, v_fogFactor

// ubuntu-touch: vs_mesh_texgen_skin.sc for the light programs (lighting per vertex, mesh_vs_lite.sh)
#include <bgfx_shader.sh>
#include "skin_common.sh"
#include "mesh_vs_lite.sh"
#include "mesh_texcoord.sh"

void main()
{
    vec3 skinnedPosition;
    vec3 skinnedNormal;
    ApplyRigidSkinning(a_position, a_normal, a_texcoord2, skinnedPosition, skinnedNormal);

    vec4 position = vec4(skinnedPosition, 1.0);
    gl_Position = mul(u_modelViewProj, position);

    vec3 viewPos = mul(u_modelView, position).xyz;
    vec3 viewNormal = normalize(mul(u_modelView, vec4(skinnedNormal, 0.0)).xyz);

    v_texcoord0 = ResolveTexcoord(0,
        u_meshTexgenMode.y > 0.5 ? a_texcoord1 : a_texcoord0, viewPos, viewNormal);
    v_texcoord1 = ResolveTexcoord(1,
        u_meshTexgenMode.w > 0.5 ? a_texcoord1 : a_texcoord0, viewPos, viewNormal);

    vec3 worldPos = mul(u_model[0], position).xyz;
    vec3 worldNormal = mul(u_model[0], vec4(skinnedNormal, 0.0)).xyz;
    v_color0 = ComputeMaterialColor(worldNormal, worldPos, a_color0);
    v_fogFactor = ComputeVertexFog(viewPos);
}
