$input v_color0, v_texcoord0, v_texcoord1, v_fogFactor

// ubuntu-touch: fs_mesh_lite.sc without the alpha test (see fs_mesh_opaque.sc)
#define GGC_MESH_NO_ALPHA_TEST 1
#include "fs_mesh_lite_body.sh"
