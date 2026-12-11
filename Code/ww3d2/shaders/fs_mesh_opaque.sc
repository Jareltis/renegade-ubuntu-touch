$input v_color0, v_texcoord0, v_texcoord1, v_fogFactor, v_worldPos, v_viewDepth, v_worldNormal, v_shadowProj0, v_shadowProj1, v_shadowProj2

// ubuntu-touch: fs_mesh without the alpha test, for every draw that has none. A shader that can
// discard keeps the GPU from testing depth before it shades a pixel (and Mali from dropping pixels
// that later ones cover), so with the alpha test in every draw's shader everything hidden behind the
// nearest wall was shaded in full on a phone.
#define GGC_MESH_NO_ALPHA_TEST 1
#include "fs_mesh_body.sh"
