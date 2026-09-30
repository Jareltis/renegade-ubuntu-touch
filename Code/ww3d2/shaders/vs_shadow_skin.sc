$input a_position, a_texcoord2

#include <bgfx_shader.sh>
#include "skin_common.sh"

void main()
{
    vec3 skinnedPosition = ApplyRigidSkinningPosition(a_position, a_texcoord2);
    gl_Position = mul(u_modelViewProj, vec4(skinnedPosition, 1.0));
}
