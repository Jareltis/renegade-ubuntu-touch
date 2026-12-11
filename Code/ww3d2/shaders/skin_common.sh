// ubuntu-touch: highp. A sampler is lowp by default in GLSL ES, and the shader compiler carried that into
// everything made from the palette: the bone rows (with world-space translations of hundreds of units),
// the skinned position and normal, the world position and the generated texture coordinates. A desktop
// GPU computes lowp in 32 bits anyway; a phone's (Mali) in 16 bits, which keep 11 significant bits: at
// the start of the first mission (the player at x = -162) every skinned vertex snapped to a grid of 0.125
// units, at 256-512 units from the map's origin to 0.25, farther to 0.5 and 1. Fingers, faces, mouths and
// limbs of every character out of place, the worse the farther from the origin, and twitching as they
// moved.
#if BGFX_SHADER_LANGUAGE_ESSL
uniform highp sampler2D s_skinPalette;
#else
SAMPLER2D(s_skinPalette, 3);
#endif
uniform vec4 u_skinPaletteInfo;

vec4 FetchSkinPaletteTexel(float texelOffset)
{
    vec2 uv = vec2(
        (texelOffset + 0.5) * u_skinPaletteInfo.y,
        (u_skinPaletteInfo.x + 0.5) * u_skinPaletteInfo.z);
    return texture2DLod(s_skinPalette, uv, 0.0);
}

void ApplyRigidSkinning(vec3 position, vec3 normal, float boneIndex, out vec3 skinnedPosition, out vec3 skinnedNormal)
{
    float baseOffset = boneIndex * 3.0;
    vec4 row0 = FetchSkinPaletteTexel(baseOffset + 0.0);
    vec4 row1 = FetchSkinPaletteTexel(baseOffset + 1.0);
    vec4 row2 = FetchSkinPaletteTexel(baseOffset + 2.0);

    skinnedPosition = vec3(
        dot(row0.xyz, position) + row0.w,
        dot(row1.xyz, position) + row1.w,
        dot(row2.xyz, position) + row2.w);
    skinnedNormal = vec3(
        dot(row0.xyz, normal),
        dot(row1.xyz, normal),
        dot(row2.xyz, normal));
}

vec3 ApplyRigidSkinningPosition(vec3 position, float boneIndex)
{
    float baseOffset = boneIndex * 3.0;
    vec4 row0 = FetchSkinPaletteTexel(baseOffset + 0.0);
    vec4 row1 = FetchSkinPaletteTexel(baseOffset + 1.0);
    vec4 row2 = FetchSkinPaletteTexel(baseOffset + 2.0);

    return vec3(
        dot(row0.xyz, position) + row0.w,
        dot(row1.xyz, position) + row1.w,
        dot(row2.xyz, position) + row2.w);
}
