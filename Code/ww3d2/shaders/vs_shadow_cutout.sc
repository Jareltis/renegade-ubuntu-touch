$input a_position, a_normal, a_color0, a_texcoord0, a_texcoord1, a_texcoord2, a_texcoord3, a_texcoord4, a_texcoord5, a_texcoord6, a_texcoord7
$output v_color0, v_texcoord0, v_texcoord1

#include <bgfx_shader.sh>
#include "mesh_texcoord.sh"

// Mapping uses the draw's main camera, not the cascade's u_modelView.
uniform mat4 u_shadowMaterialModelView;

void main()
{
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    v_color0 = a_color0;

    vec3 viewPos = mul(u_shadowMaterialModelView, vec4(a_position, 1.0)).xyz;
    vec3 viewNormal = normalize(mul(u_shadowMaterialModelView, vec4(a_normal, 0.0)).xyz);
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
}
