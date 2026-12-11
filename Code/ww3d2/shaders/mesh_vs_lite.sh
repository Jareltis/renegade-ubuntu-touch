// ubuntu-touch: the vertex half of the light mesh programs (vs_mesh_lite*.sc). The material is lit
// per vertex, as the original game's D3D8 fixed-function pipeline did it (mesh_lighting.sh), and the
// pixel shader (fs_mesh_lite_body.sh) gets only the lit colour, two texture coordinates and the fog
// amount, where the full programs hand every pixel ten values (world position and normal, shadow
// map positions) for per-pixel lighting and shadow receiving.
#include "mesh_common.sh"
#include "mesh_lighting.sh"

// u_meshFogConfig.x = fogEnabled (0 or 1)
// u_meshFogConfig.y = fogStart
// u_meshFogConfig.z = fogEnd
// u_meshFogConfig.w = rangeFogSign (1.0 = range, -1.0 = planar)
uniform vec4 u_meshFogConfig;

// as vs_mesh.sc computes v_fogFactor
float ComputeVertexFog(vec3 viewPos)
{
    if (u_meshFogConfig.x > 0.5) {
        float dist = u_meshFogConfig.w > 0.0 ? length(viewPos) : abs(viewPos.z);
        float factor = (u_meshFogConfig.z - dist) / max(u_meshFogConfig.z - u_meshFogConfig.y, 1.0e-4);
        return 1.0 - clamp(factor, 0.0, 1.0);
    }
    return 0.0;
}
