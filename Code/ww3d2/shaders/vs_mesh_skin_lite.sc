$input a_position, a_normal, a_color0, a_texcoord0, a_texcoord1, a_texcoord2
$output v_color0, v_texcoord0, v_texcoord1, v_fogFactor

// ubuntu-touch: vs_mesh_skin.sc for the light programs (lighting per vertex, mesh_vs_lite.sh)
#include <bgfx_shader.sh>
#include "skin_common.sh"
#include "mesh_vs_lite.sh"

void main()
{
    vec3 skinnedPosition;
    vec3 skinnedNormal;
    ApplyRigidSkinning(a_position, a_normal, a_texcoord2, skinnedPosition, skinnedNormal);

    vec4 position = vec4(skinnedPosition, 1.0);
    gl_Position = mul(u_modelViewProj, position);
    v_texcoord0 = a_texcoord0;
    v_texcoord1 = a_texcoord1;

    vec3 worldPos = mul(u_model[0], position).xyz;
    vec3 worldNormal = mul(u_model[0], vec4(skinnedNormal, 0.0)).xyz;
    v_color0 = ComputeMaterialColor(worldNormal, worldPos, a_color0);
    v_fogFactor = ComputeVertexFog(mul(u_modelView, position).xyz);
}
