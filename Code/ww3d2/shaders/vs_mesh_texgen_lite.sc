$input a_position, a_normal, a_color0, a_texcoord0, a_texcoord1, a_texcoord2, a_texcoord3, a_texcoord4, a_texcoord5, a_texcoord6, a_texcoord7
$output v_color0, v_texcoord0, v_texcoord1, v_fogFactor

// ubuntu-touch: vs_mesh_texgen.sc for the light programs (lighting per vertex, mesh_vs_lite.sh)
#include <bgfx_shader.sh>
#include "mesh_vs_lite.sh"
#include "mesh_texcoord.sh"

void main()
{
    vec4 position = vec4(a_position, 1.0);
    gl_Position = mul(u_modelViewProj, position);

    vec3 viewPos = mul(u_modelView, position).xyz;
    vec3 viewNormal = normalize(mul(u_modelView, vec4(a_normal, 0.0)).xyz);

    v_texcoord0 = ResolveTexcoord(0,
        SelectUVSource(u_meshTexgenMode.y,
        a_texcoord0, a_texcoord1, a_texcoord2, a_texcoord3,
        a_texcoord4, a_texcoord5, a_texcoord6, a_texcoord7),
        viewPos, viewNormal);
    v_texcoord1 = ResolveTexcoord(1,
        SelectUVSource(u_meshTexgenMode.w,
        a_texcoord0, a_texcoord1, a_texcoord2, a_texcoord3,
        a_texcoord4, a_texcoord5, a_texcoord6, a_texcoord7),
        viewPos, viewNormal);

    vec3 worldPos = mul(u_model[0], position).xyz;
    vec3 worldNormal = mul(u_model[0], vec4(a_normal, 0.0)).xyz;
    v_color0 = ComputeMaterialColor(worldNormal, worldPos, a_color0);
    v_fogFactor = ComputeVertexFog(viewPos);
}
