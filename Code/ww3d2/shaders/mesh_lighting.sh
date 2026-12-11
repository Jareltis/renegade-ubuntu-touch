// Mesh lighting as the D3D8 fixed-function pipeline did it: emissive, scene ambient and up to four
// lights (ambient and diffuse, range and spot attenuation). Shared by fs_mesh_body.sh, which lights
// every pixel (the full programs, for shadow receivers and bump-mapped materials), and the vertex
// shaders of the light programs (vs_mesh_lite*.sc), which light every vertex like the original game.
// ubuntu-touch: the lighting code of fs_mesh_body.sh, moved here with the same arithmetic.
// Needs mesh_common.sh (ResolveMaterialAlpha) included first.

// u_meshLitConfig.x = lighting mode: 0=unlit, 1=emissive-only (no normals), 2=lit
// u_meshLitConfig.y = diffuseSource (0=material, 1=vertex color)
// u_meshLitConfig.z = ambientSource (0=material, 1=vertex color)
// u_meshLitConfig.w = emissiveSource (0=material, 1=vertex color)
uniform vec4 u_meshLitConfig;
uniform vec4 u_meshMaterialAmbient;
uniform vec4 u_meshMaterialDiffuse;
uniform vec4 u_meshMaterialEmissive;
uniform vec4 u_meshSceneAmbient;
#define MAX_SUBMIT_LIGHTS 16
uniform vec4 u_meshLightPosType[MAX_SUBMIT_LIGHTS];
uniform vec4 u_meshLightDirSpot[MAX_SUBMIT_LIGHTS];
uniform vec4 u_meshLightDiffuseRange[MAX_SUBMIT_LIGHTS];
uniform vec4 u_meshLightAmbientAtten[MAX_SUBMIT_LIGHTS];

vec4 ResolveColorSource(float source, vec4 materialColor, vec4 vertexColor)
{
    return source > 0.5 ? vertexColor : materialColor;
}

float ComputeLightAttenuation(float lightType, float range, float attenStart, float distance)
{
    if (lightType < 1.5) {
        return 1.0;
    }

    if (range <= 0.0 || distance > range) {
        return 0.0;
    }

    if (attenStart + 1.0e-4 < range) {
        return clamp(1.0 - (distance - attenStart) / max(range - attenStart, 1.0e-4), 0.0, 1.0);
    }

    return 1.0;
}

float ComputeSpotAttenuation(vec3 lightDirection, float spotCos, vec3 fragmentToLight)
{
    if (spotCos < -1.5) {
        return 1.0;
    }

    float cone = (dot(normalize(lightDirection), -fragmentToLight) - spotCos) / max(1.0 - spotCos, 1.0e-5);
    return clamp(cone, 0.0, 1.0);
}

// Lighting mode 2: emissive + scene ambient + each light's ambient and diffuse, not clamped.
// N: the unit world-space normal; colorSource: the vertex color, where the material takes it from there.
vec3 ComputeLitColor(vec3 N, vec3 worldPos, vec4 colorSource)
{
    vec4 diffuse = ResolveColorSource(u_meshLitConfig.y, u_meshMaterialDiffuse, colorSource);
    vec4 emissive = ResolveColorSource(u_meshLitConfig.w, u_meshMaterialEmissive, colorSource);
    vec4 ambient = ResolveColorSource(u_meshLitConfig.z, u_meshMaterialAmbient, colorSource);
    vec3 litColor = emissive.rgb + (u_meshSceneAmbient.rgb * ambient.rgb);

    // u_meshSceneAmbient.w: the light slots in use (lights are packed from slot 0); on a phone
    // GPU the loop over all 16 slots for every pixel was most of a frame
    int lightSlots = int(u_meshSceneAmbient.w + 0.5);
    for (int i = 0; i < MAX_SUBMIT_LIGHTS; ++i) {
        if (i >= lightSlots) {
            break;
        }
        float lightType = u_meshLightPosType[i].w;
        if (lightType > 0.5) {
            vec3 L = vec3_splat(0.0);
            float distanceToLight = 0.0;

            if (lightType < 1.5) {
                L = -normalize(u_meshLightDirSpot[i].xyz);
            } else {
                vec3 toLight = u_meshLightPosType[i].xyz - worldPos;
                distanceToLight = length(toLight);
                if (distanceToLight > 1.0e-6) {
                    L = toLight / distanceToLight;
                }
            }

            float attenuation = ComputeLightAttenuation(
                lightType,
                u_meshLightDiffuseRange[i].w,
                u_meshLightAmbientAtten[i].w,
                distanceToLight);

            if (lightType > 2.5) {
                attenuation *= ComputeSpotAttenuation(u_meshLightDirSpot[i].xyz, u_meshLightDirSpot[i].w, L);
            }

            litColor += u_meshLightAmbientAtten[i].rgb * ambient.rgb * attenuation;

            if (lightType < 1.5 || distanceToLight > 1.0e-6) {
                float ndotl = max(dot(N, L), 0.0);
                litColor += u_meshLightDiffuseRange[i].rgb * diffuse.rgb * (attenuation * ndotl);
            }
        }
    }
    return litColor;
}

// The colour a lit or unlit material starts from (before its textures), with its alpha, for one
// pixel (fs_mesh_body.sh) or one vertex (the light programs). normal: world space, any length.
vec4 ComputeMaterialColor(vec3 normal, vec3 worldPos, vec4 colorSource)
{
    float litMode = u_meshLitConfig.x;
    float alpha = ResolveMaterialAlpha(u_meshLitConfig, u_meshMaterialDiffuse.a, colorSource.a);
    if (litMode < 0.5) {
        // Unlit: vertex color passthrough
        return vec4(colorSource.rgb, alpha);
    }
    if (litMode < 1.5) {
        // Lit, no normals: emissive only (D3D8 behavior)
        vec4 emissive = ResolveColorSource(u_meshLitConfig.w, u_meshMaterialEmissive, colorSource);
        return vec4(clamp(emissive.rgb, vec3_splat(0.0), vec3_splat(1.0)), alpha);
    }
    // Full lighting
    return vec4(clamp(ComputeLitColor(normalize(normal), worldPos, colorSource), vec3_splat(0.0), vec3_splat(1.0)), alpha);
}
