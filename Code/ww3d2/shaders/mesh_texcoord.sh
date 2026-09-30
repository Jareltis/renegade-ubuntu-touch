// Texture coordinates shared by main materials and cutout shadow casters.
// (mode0, UV source0, mode1, UV source1): 0=UV, 1=normal, 2=position, 3=reflection.
uniform vec4 u_meshTexgenMode;
// 0=disabled, 1=COUNT2, 2=COUNT3_PROJECTED.
uniform vec4 u_meshTexTransformFlags;
uniform mat4 u_meshTexTransform0;
uniform mat4 u_meshTexTransform1;

vec2 SelectUVSource(float uvSource,
    vec2 uv0, vec2 uv1, vec2 uv2, vec2 uv3,
    vec2 uv4, vec2 uv5, vec2 uv6, vec2 uv7)
{
    int idx = int(uvSource + 0.5);
    if (idx <= 0) return uv0;
    if (idx == 1) return uv1;
    if (idx == 2) return uv2;
    if (idx == 3) return uv3;
    if (idx == 4) return uv4;
    if (idx == 5) return uv5;
    if (idx == 6) return uv6;
    return uv7;
}

vec2 ResolveTexcoord(int stage, vec2 selectedUV, vec3 viewPosition, vec3 viewNormal)
{
    float texgenMode = stage == 0 ? u_meshTexgenMode.x : u_meshTexgenMode.z;
    float transformFlags = stage == 0 ? u_meshTexTransformFlags.x : u_meshTexTransformFlags.y;

    vec4 coordinate;
    if (texgenMode < 0.5) {
        // Legacy COUNT2 mappers put UV offsets in the matrix Z column.
        coordinate = vec4(selectedUV, 1.0, 1.0);
    } else if (texgenMode < 1.5) {
        coordinate = vec4(viewNormal, 1.0);
    } else if (texgenMode < 2.5) {
        coordinate = vec4(viewPosition, 1.0);
    } else {
        vec3 eyeVector = normalize(-viewPosition);
        vec3 reflection = viewNormal * (2.0 * dot(viewNormal, eyeVector)) - eyeVector;
        coordinate = vec4(reflection, 1.0);
    }

    if (transformFlags > 0.5) {
        mat4 texMatrix = stage == 0 ? u_meshTexTransform0 : u_meshTexTransform1;
        coordinate = mul(texMatrix, coordinate);
        if (transformFlags > 1.5) {
            float q = coordinate.z;
            if (abs(q) > 1.0e-6) {
                coordinate.xy /= q;
            }
        }
    }

    return coordinate.xy;
}
