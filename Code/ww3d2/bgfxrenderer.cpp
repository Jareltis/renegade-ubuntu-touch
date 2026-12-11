#include "bgfxrenderer.h"

#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <cstring>
void Dynamic_VB_Profile_Report(unsigned frames);	// bgfxdynamicbuffer.cpp (GGC_DRAW_PROFILE)
#include <cmath>
#include <mutex>
#include <algorithm>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

#include <bgfx/bgfx.h>
#include <bgfx/platform.h>

#include "dx8wrapper.h"
#include "htree.h"
#include "indexbuffer.h"
#include "mesh.h"
#include "pot.h"
#include "presentrotation.h"
#include "rawfile.h"
#include "shadowmap.h"
#include "surfaceclass.h"
#include "texture.h"
#include "textureloader.h"
#include "vertmaterial.h"
#include "vertexbuffer.h"
#include "vertexformat.h"
#include "ww3d.h"
#include "wwdebug.h"
#include "wwperfmon.h"

bool BgfxRenderer::IsInitted = false;
uint32_t BgfxRenderer::Width = 0;
uint32_t BgfxRenderer::Height = 0;
uint32_t BgfxRenderer::ActiveWidth = 0;
uint32_t BgfxRenderer::ActiveHeight = 0;
uint32_t BgfxRenderer::BitDepth = 32;
bool BgfxRenderer::Windowed = true;
void *BgfxRenderer::WindowHandle = nullptr;
bgfx::PlatformData BgfxRenderer::PlatformData = {};
bgfx::VertexLayout BgfxRenderer::FixedFunctionLayout;
bgfx::VertexLayout BgfxRenderer::OverlayVertexLayout;
bgfx::TextureHandle BgfxRenderer::WhiteTexture = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::Texture0Uniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::Texture1Uniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::OverlayConfigUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MovieYUVConfigUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshFogConfigUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshFogColorUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshFragConfigUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshFragConfig2Uniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshLitConfigUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshMaterialAmbientUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshMaterialDiffuseUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshMaterialEmissiveUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshSceneAmbientUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshLightPosTypeUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshLightDirSpotUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshLightDiffuseRangeUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshLightAmbientAttenUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshBumpEnvMatUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshBumpEnvLumUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshTexgenModeUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshTexTransformFlagsUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshTexTransform0Uniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshTexTransform1Uniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::ShadowMaterialModelViewUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshSkinPaletteUniform = BGFX_INVALID_HANDLE;
bgfx::UniformHandle BgfxRenderer::MeshSkinPaletteInfoUniform = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle BgfxRenderer::OverlayProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle BgfxRenderer::MovieYUVProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle BgfxRenderer::MeshProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle BgfxRenderer::MeshTexgenProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle BgfxRenderer::MeshSkinProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle BgfxRenderer::MeshSkinTexgenProgram = BGFX_INVALID_HANDLE;

namespace
{
// ubuntu-touch: the mesh programs without the alpha test (fs_mesh_opaque.sc), for every draw without
// one: a shader that may discard keeps the GPU from testing depth before shading, and on a phone's tile
// GPU every layer hidden behind the nearest wall was shaded in full (a view at the GDI barracks: 33 ms
// of GPU time per frame). GGC_MESH_DISCARD_ALWAYS=1 uses the alpha test programs for every draw again.
bgfx::ProgramHandle MeshOpaqueProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle MeshTexgenOpaqueProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle MeshSkinOpaqueProgram = BGFX_INVALID_HANDLE;
bgfx::ProgramHandle MeshSkinTexgenOpaqueProgram = BGFX_INVALID_HANDLE;

// ubuntu-touch: the light programs (vs_mesh*_lite.sc, fs_mesh_lite*.sc), for every draw that neither
// receives shadows nor uses bump mapping (with shadows off, all of them). The material is lit per
// vertex, as the original game's D3D8 fixed-function pipeline did it, and a pixel gets four values
// from the vertex shader instead of ten. Index: [texgen][skinned][alpha test].
bgfx::ProgramHandle MeshLitePrograms[2][2][2] = {
    {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}, {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}},
    {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}, {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}}};
}
Matrix4 BgfxRenderer::CurrentViewMatrix(true);
Matrix4 BgfxRenderer::CurrentProjectionMatrix(true);

namespace
{
bgfx::RendererType::Enum RequestedRenderer = bgfx::RendererType::Count;

constexpr unsigned kUnsetRenderState = 0x12345678u;
constexpr std::uint32_t MaxSubmitLights = WW3D::MAX_SUBMIT_LIGHTS;
constexpr uint16_t SkinPaletteWidth = 1024;
constexpr uint16_t SkinPaletteHeight = 512;
constexpr uint16_t InvalidFrameBufferIndex = UINT16_MAX;

// Keep frame-local geometry in reusable dynamic buffers. bgfx's GL transient
// path recreates its entire buffer capacity on every populated frame.
constexpr uint32_t GeometryStreamFrameCount = 3;
constexpr uint32_t InitialStreamVertexBytes = 64u << 10;
constexpr uint32_t InitialStreamIndexCount = 8u << 10;

struct StreamVertexBuffer
{
    bgfx::DynamicVertexBufferHandle Handle;
    uint32_t LayoutHash;
    uint32_t Capacity;
    uint32_t Used;
};

struct StreamIndexBuffer
{
    bgfx::DynamicIndexBufferHandle Handle;
    uint32_t Capacity;
    uint32_t Used;
};

struct GeometryStreamFrame
{
    std::vector<StreamVertexBuffer> Vertices;
    std::vector<StreamIndexBuffer> Indices;
};

GeometryStreamFrame GeometryStreamFrames[GeometryStreamFrameCount];
uint32_t GeometryStreamFrameIndex = 0;

bgfx::DynamicVertexBufferHandle Allocate_Stream_Vertices(
    const bgfx::VertexLayout &layout, uint32_t count, uint32_t &first_vertex)
{
    std::vector<StreamVertexBuffer> &buffers = GeometryStreamFrames[GeometryStreamFrameIndex].Vertices;
    uint32_t capacity = std::max(count, InitialStreamVertexBytes / layout.getStride());
    for (StreamVertexBuffer &buffer : buffers) {
        if (buffer.LayoutHash != layout.m_hash) {
            continue;
        }
        if (count <= buffer.Capacity - buffer.Used) {
            first_vertex = buffer.Used;
            buffer.Used += count;
            return buffer.Handle;
        }
        capacity = std::max(capacity, buffer.Capacity * 2);
    }

    // Add storage rather than resize a handle already bound by earlier draws.
    // Updates execute before all sorted draws, so their slices must not overlap.
    const bgfx::DynamicVertexBufferHandle handle = bgfx::createDynamicVertexBuffer(capacity, layout);
    if (bgfx::isValid(handle)) {
        buffers.push_back({handle, layout.m_hash, capacity, count});
        first_vertex = 0;
    }
    return handle;
}

bgfx::DynamicIndexBufferHandle Allocate_Stream_Indices(uint32_t count, uint32_t &first_index)
{
    std::vector<StreamIndexBuffer> &buffers = GeometryStreamFrames[GeometryStreamFrameIndex].Indices;
    uint32_t capacity = std::max(count, InitialStreamIndexCount);
    for (StreamIndexBuffer &buffer : buffers) {
        if (count <= buffer.Capacity - buffer.Used) {
            first_index = buffer.Used;
            buffer.Used += count;
            return buffer.Handle;
        }
        capacity = std::max(capacity, buffer.Capacity * 2);
    }

    const bgfx::DynamicIndexBufferHandle handle = bgfx::createDynamicIndexBuffer(capacity);
    if (bgfx::isValid(handle)) {
        buffers.push_back({handle, capacity, count});
        first_index = 0;
    }
    return handle;
}


// ubuntu-touch: GGC_DRAW_PROFILE=1 counts the draws of a frame by the kind of geometry buffer they come
// from and the vertex bytes each kind copies into the per-frame stream buffers; averages per frame on
// stderr every two seconds.
struct DrawProfile
{
    int enabled = -1;
    uint32_t frames = 0;
    uint64_t lastReport = 0;
    uint32_t draws[4][2] = {};      // [buffer type][direct]
    uint64_t streamBytes[4] = {};
    uint32_t shadowOnly = 0;

    bool On()
    {
        if (enabled < 0) {
            const char *value = std::getenv("GGC_DRAW_PROFILE");
            enabled = (value != nullptr && value[0] == '1') ? 1 : 0;
        }
        return enabled != 0;
    }

    void Frame()
    {
        if (!On()) {
            return;
        }
        ++frames;
        const uint64_t now = SDL_GetTicks();
        if (lastReport == 0) {
            lastReport = now;
            return;
        }
        if (now - lastReport < 2000 || frames == 0) {
            return;
        }
        static const char *const names[4] = { "static", "sorting", "dynamic", "dynamic-sorting" };
        std::fprintf(stderr, "[draws] per frame (%u frames):", frames);
        for (int type = 0; type < 4; ++type) {
            std::fprintf(stderr, " %s %.0f (direct %.0f, %.0f KB)", names[type],
                double(draws[type][0] + draws[type][1]) / frames, double(draws[type][1]) / frames,
                double(streamBytes[type]) / 1024.0 / frames);
        }
        std::fprintf(stderr, "; shadow-only %.0f\n", double(shadowOnly) / frames);
        Dynamic_VB_Profile_Report(frames);
        frames = 0;
        lastReport = now;
        std::memset(draws, 0, sizeof(draws));
        std::memset(streamBytes, 0, sizeof(streamBytes));
        shadowOnly = 0;
    }
};
DrawProfile TheDrawProfile;

// ubuntu-touch: dynamic vertex buffers copied whole to this frame's stream, so that every further
// draw from the same buffer in the frame uses that copy. The sorting renderer puts all sorted polygons
// of a pass into one dynamic buffer and draws it in hundreds of runs (one per change of object along
// the depth order); copying each run's whole vertex range again moved about 10 MB per frame on a
// phone. A buffer's serial names its contents (a write gives it a new one), so a copy is only used
// for the contents it was made from.
struct StreamCopy
{
    uint32_t Serial;
    uint32_t LayoutHash;
    bgfx::DynamicVertexBufferHandle Handle;
    uint32_t FirstVertex;
    uint32_t VertexCount;
};
std::vector<StreamCopy> StreamCopies;

void Advance_Geometry_Stream_Frame()
{
    StreamCopies.clear();
    TheDrawProfile.Frame();
    GeometryStreamFrameIndex = (GeometryStreamFrameIndex + 1) % GeometryStreamFrameCount;
    GeometryStreamFrame &frame = GeometryStreamFrames[GeometryStreamFrameIndex];
    for (StreamVertexBuffer &buffer : frame.Vertices) {
        buffer.Used = 0;
    }
    for (StreamIndexBuffer &buffer : frame.Indices) {
        buffer.Used = 0;
    }
}

void Destroy_Geometry_Streams()
{
    for (GeometryStreamFrame &frame : GeometryStreamFrames) {
        for (const StreamVertexBuffer &buffer : frame.Vertices) {
            bgfx::destroy(buffer.Handle);
        }
        for (const StreamIndexBuffer &buffer : frame.Indices) {
            bgfx::destroy(buffer.Handle);
        }
        frame.Vertices.clear();
        frame.Indices.clear();
    }
    GeometryStreamFrameIndex = 0;
}

struct ViewTransformState
{
    Matrix4 View;
    Matrix4 Projection;
    uint16_t FrameBufferIndex = InvalidFrameBufferIndex;
    uint16_t ViewportX = 0;
    uint16_t ViewportY = 0;
    uint16_t ViewportWidth = 0;
    uint16_t ViewportHeight = 0;
    uint16_t ViewId = 0;
    bgfx::ViewMode::Enum Mode = bgfx::ViewMode::Default;
};

struct CapturedMovieFrame
{
    uint32_t Width = 0;
    uint32_t Height = 0;
    uint32_t Pitch = 0;
    bool YFlip = false;
    std::vector<uint8_t> Pixels;
    uint64_t Sequence = 0;
};

struct RendererDescriptor
{
    bgfx::RendererType::Enum Type;
    const char *OptionName;
    const char *DisplayName;
};

constexpr RendererDescriptor RendererDescriptors[] = {
    {bgfx::RendererType::Direct3D11, "d3d11", "Direct3D11"},
    {bgfx::RendererType::Direct3D12, "d3d12", "Direct3D12"},
    {bgfx::RendererType::Metal, "metal", "Metal"},
    {bgfx::RendererType::OpenGLES, "opengles", "OpenGLES"},
    {bgfx::RendererType::OpenGL, "opengl", "OpenGL"},
    {bgfx::RendererType::Vulkan, "vulkan", "Vulkan"},
    {bgfx::RendererType::WebGPU, "webgpu", "WebGPU"},
};

struct BgfxOverlayVertex
{
    float X;
    float Y;
    float Z;
    std::uint32_t Diffuse;
    float U0;
    float V0;
};

struct QueuedOverlaySubmission
{
    enum class Type
    {
        Overlay,
        YuvOverlay,
    };

    Type SubmissionType = Type::Overlay;
	std::uint32_t VertexOffset = 0;
	std::uint32_t VertexCount = 0;
	std::uint32_t IndexOffset = 0;
	std::uint32_t IndexCount = 0;
	TextureClass *Texture = nullptr;
    TextureClass *FrameBufferTexture = nullptr;
	WW3D::OverlayStateDesc State;
	bool HasTexture = false;
	bgfx::TextureHandle LumaTexture = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle ChromaTexture = BGFX_INVALID_HANDLE;
    std::uint32_t SamplerFlags = 0;
    bool FullRangeVideo = false;
    std::uint32_t TargetWidth = 0;
    std::uint32_t TargetHeight = 0;
};

constexpr uint16_t FirstDynamicViewId = 3; // 0-2 reserved for shadow cascades
const float IdentityMatrix[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f};
bool AutoScreenshotEnabled = false;
bool AutoScreenshotRequested = false;
uint32_t AutoScreenshotDelayMs = 0;
uint32_t AutoScreenshotStartTicks = 0;
std::string AutoScreenshotPath;
bgfx::TextureHandle BlackTexture = BGFX_INVALID_HANDLE;
uint16_t CurrentMainViewId = FirstDynamicViewId;
uint16_t NextDynamicViewId = FirstDynamicViewId;
uint32_t PendingViewportX = 0;
uint32_t PendingViewportY = 0;
uint32_t PendingViewportWidth = 0;
uint32_t PendingViewportHeight = 0;
TextureClass *CurrentRenderTargetTexture = nullptr;
ViewTransformState ConfiguredView;
bool ConfiguredViewValid = false;
std::mutex MovieCaptureMutex;
bool MovieCaptureActive = false;
bool MovieCaptureConfigured = false;
bgfx::TextureFormat::Enum MovieCaptureFormat = bgfx::TextureFormat::Count;
float MovieCaptureFrameRate = 0.0f;
std::string MovieCaptureBasePath;
uint32_t MovieCaptureFrameIndex = 0;
uint64_t MovieCaptureSequence = 0;
uint64_t MovieCaptureConsumedSequence = 0;
CapturedMovieFrame LatestMovieFrame;
bgfx::TextureHandle SkinPaletteTexture = BGFX_INVALID_HANDLE;
struct SkinPaletteEntry
{
    const MeshClass *Mesh = nullptr;
    uint16_t Row = 0;
};
std::vector<SkinPaletteEntry> SkinPaletteEntries;
uint16_t NextSkinPaletteRow = 0;
float CurrentSkinPaletteInfo[4] = {};
bool CurrentSkinPaletteValid = false;
std::vector<QueuedOverlaySubmission> OverlaySubmissionQueue;
std::vector<BgfxOverlayVertex> OverlaySubmissionVertices;
std::vector<std::uint16_t> OverlaySubmissionIndices;
std::vector<bgfx::TextureHandle> DeferredTextureDestroys;

void Release_Texture_Reference(TextureClass *&texture)
{
    if (texture != nullptr) {
        texture->Release_Ref();
        texture = nullptr;
    }
}

bgfx::FrameBufferHandle Resolve_Frame_Buffer(TextureClass *texture)
{
    if (texture == nullptr) {
        return BGFX_INVALID_HANDLE;
    }

    return texture->Get_Bgfx_Frame_Buffer();
}

// ubuntu-touch: present transform for phones (rotation and render scale, see presentrotation.h).
// While it is active, every view that drew to the window draws into a "present" target of the
// logical size (landscape, possibly smaller than the window) instead, and the last view of each
// frame draws that target rotated and stretched into the window. BgfxRenderer::Width/Height hold
// the logical size; the window's (back buffer's) pixel size is kept here.
struct PresentTransformState
{
    bgfx::FrameBufferHandle FrameBuffer = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle Color = BGFX_INVALID_HANDLE;
    uint32_t TargetWidth = 0;
    uint32_t TargetHeight = 0;
    uint32_t PhysicalWidth = 0;
    uint32_t PhysicalHeight = 0;
};
PresentTransformState PresentTransform;

bool Present_Transform_Active()
{
    return GgcPresentRotation::Active();
}

bgfx::FrameBufferHandle Get_Present_Frame_Buffer()
{
    if (Present_Transform_Active() && bgfx::isValid(PresentTransform.FrameBuffer)) {
        return PresentTransform.FrameBuffer;
    }
    bgfx::FrameBufferHandle back_buffer = BGFX_INVALID_HANDLE;
    return back_buffer;
}

bgfx::FrameBufferHandle Get_Current_Frame_Buffer()
{
    if (CurrentRenderTargetTexture == nullptr) {
        return Get_Present_Frame_Buffer();
    }
    return Resolve_Frame_Buffer(CurrentRenderTargetTexture);
}

// Static quads of the present pass, one per rotation (0, 90, 270): the pass is the last thing of a
// frame and must reach the screen even when the frame used up the geometry streams.
bgfx::VertexBufferHandle PresentQuads[3] = { BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE };
// Full-window quad that sets the window's alpha to 1 when there is no present pass.
bgfx::VertexBufferHandle OpaqueAlphaQuad = BGFX_INVALID_HANDLE;

struct PresentVertex
{
    float X, Y, Z;
    std::uint32_t Color;
    float U, V;
};

uint32_t Physical_Back_Buffer_Width(uint32_t logical_width)
{
    return (PresentTransform.PhysicalWidth > 0) ? PresentTransform.PhysicalWidth : logical_width;
}

uint32_t Physical_Back_Buffer_Height(uint32_t logical_height)
{
    return (PresentTransform.PhysicalHeight > 0) ? PresentTransform.PhysicalHeight : logical_height;
}

void Destroy_Present_Target()
{
    if (bgfx::isValid(PresentTransform.FrameBuffer)) {
        bgfx::destroy(PresentTransform.FrameBuffer); // created with destroyTextures = true
    }
    PresentTransform.FrameBuffer = BGFX_INVALID_HANDLE;
    PresentTransform.Color = BGFX_INVALID_HANDLE;
    PresentTransform.TargetWidth = 0;
    PresentTransform.TargetHeight = 0;
}

void Destroy_Present_Resources()
{
    Destroy_Present_Target();
    for (bgfx::VertexBufferHandle &quad : PresentQuads) {
        if (bgfx::isValid(quad)) {
            bgfx::destroy(quad);
        }
        quad = BGFX_INVALID_HANDLE;
    }
    if (bgfx::isValid(OpaqueAlphaQuad)) {
        bgfx::destroy(OpaqueAlphaQuad);
    }
    OpaqueAlphaQuad = BGFX_INVALID_HANDLE;
}

void Ensure_Present_Target(uint32_t logical_width, uint32_t logical_height)
{
    if (!Present_Transform_Active() || logical_width == 0 || logical_height == 0) {
        return;
    }
    if (bgfx::isValid(PresentTransform.FrameBuffer)
        && PresentTransform.TargetWidth == logical_width
        && PresentTransform.TargetHeight == logical_height) {
        return;
    }
    Destroy_Present_Target();
    // OpenGL ES only guarantees RGBA8 render targets.
    bgfx::TextureHandle attachments[2];
    attachments[0] = bgfx::createTexture2D(static_cast<uint16_t>(logical_width), static_cast<uint16_t>(logical_height),
        false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
    attachments[1] = bgfx::createTexture2D(static_cast<uint16_t>(logical_width), static_cast<uint16_t>(logical_height),
        false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT_WRITE_ONLY);
    if (!bgfx::isValid(attachments[0]) || !bgfx::isValid(attachments[1])) {
        for (bgfx::TextureHandle &attachment : attachments) {
            if (bgfx::isValid(attachment)) {
                bgfx::destroy(attachment);
            }
        }
        std::fprintf(stderr, "[ggc] present target %ux%u: texture creation failed, drawing to the window directly\n",
            logical_width, logical_height);
        return;
    }
    PresentTransform.FrameBuffer = bgfx::createFrameBuffer(2, attachments, true);
    if (!bgfx::isValid(PresentTransform.FrameBuffer)) {
        bgfx::destroy(attachments[0]);
        bgfx::destroy(attachments[1]);
        PresentTransform.FrameBuffer = BGFX_INVALID_HANDLE;
        std::fprintf(stderr, "[ggc] present target %ux%u: frame buffer creation failed, drawing to the window directly\n",
            logical_width, logical_height);
        return;
    }
    PresentTransform.Color = attachments[0];
    PresentTransform.TargetWidth = logical_width;
    PresentTransform.TargetHeight = logical_height;
    bgfx::setName(PresentTransform.FrameBuffer, "PresentTransform");
    std::fprintf(stderr, "[ggc] present transform: rotation %d, target %ux%u, window %ux%u\n",
        GgcPresentRotation::GetFor(static_cast<int>(PresentTransform.PhysicalWidth), static_cast<int>(PresentTransform.PhysicalHeight)),
        logical_width, logical_height, PresentTransform.PhysicalWidth, PresentTransform.PhysicalHeight);
}

// The two views after every view the game allocates in a frame.
bgfx::ViewId Present_View_Id()
{
    const bgfx::Caps *caps = bgfx::getCaps();
    const uint32_t max_views = (caps != nullptr && caps->limits.maxViews > 0) ? caps->limits.maxViews : 256u;
    return static_cast<bgfx::ViewId>(max_views - 2u);
}

bgfx::ViewId Opaque_Alpha_View_Id()
{
    return static_cast<bgfx::ViewId>(Present_View_Id() + 1u);
}

// Draws the present target, rotated and/or stretched, into the window. Texture coordinates carry
// the rotation and the bottom-left render-target origin of GL/GLES; the stretch is bilinear.
void Submit_Present_Pass(bgfx::ProgramHandle program, bgfx::UniformHandle texture_uniform,
    bgfx::UniformHandle overlay_config_uniform, const bgfx::VertexLayout &layout)
{
    if (!Present_Transform_Active() || !bgfx::isValid(PresentTransform.FrameBuffer) || !bgfx::isValid(program)
        || !bgfx::isValid(texture_uniform) || !bgfx::isValid(overlay_config_uniform)) {
        return;
    }
    const uint32_t pw = PresentTransform.PhysicalWidth;
    const uint32_t ph = PresentTransform.PhysicalHeight;
    if (pw == 0 || ph == 0) {
        return;
    }
    const int rotation = GgcPresentRotation::GetFor(static_cast<int>(pw), static_cast<int>(ph));
    bgfx::VertexBufferHandle &quad = PresentQuads[(rotation == 90) ? 1 : (rotation == 270) ? 2 : 0];
    if (!bgfx::isValid(quad)) {
        const bgfx::Caps *caps = bgfx::getCaps();
        const bool flip_v = caps != nullptr && caps->originBottomLeft;
        PresentVertex vertices[6];
        // fx, fy: corner of the window, normalized, top-left origin.
        const auto corner = [&](PresentVertex &out, float fx, float fy) {
            out.X = fx * 2.0f - 1.0f;
            out.Y = 1.0f - fy * 2.0f;
            out.Z = 0.0f;
            out.Color = 0xffffffffu;
            float u = fx;
            float v = fy;
            if (rotation == 90) {
                u = 1.0f - fy;
                v = fx;
            } else if (rotation == 270) {
                u = fy;
                v = 1.0f - fx;
            }
            out.U = u;
            out.V = flip_v ? (1.0f - v) : v;
        };
        corner(vertices[0], 0.0f, 0.0f);
        corner(vertices[1], 1.0f, 0.0f);
        corner(vertices[2], 0.0f, 1.0f);
        corner(vertices[3], 1.0f, 0.0f);
        corner(vertices[4], 1.0f, 1.0f);
        corner(vertices[5], 0.0f, 1.0f);
        quad = bgfx::createVertexBuffer(bgfx::copy(vertices, sizeof(vertices)), layout);
        if (!bgfx::isValid(quad)) {
            return;
        }
    }

    // The picture shift (on-screen keyboard, see presentrotation.h) is given in logical pixels "up":
    // up in clip space for an upright picture, sideways for a rotated one.
    float model[16];
    std::memcpy(model, IdentityMatrix, sizeof(model));
    const float shift = GgcPresentRotation::Shift();
    if (shift > 0.0f && PresentTransform.TargetHeight > 0) {
        const float amount = 2.0f * shift / static_cast<float>(PresentTransform.TargetHeight);
        if (rotation == 90) {
            model[12] = -amount;
        } else if (rotation == 270) {
            model[12] = amount;
        } else {
            model[13] = amount;
        }
    }
    const bgfx::ViewId view = Present_View_Id();
    bgfx::setViewName(view, "PresentTransform");
    bgfx::setViewMode(view, bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(view, BGFX_INVALID_HANDLE);
    bgfx::setViewRect(view, 0, 0, static_cast<uint16_t>(pw), static_cast<uint16_t>(ph));
    bgfx::setViewTransform(view, IdentityMatrix, IdentityMatrix);
    bgfx::setViewClear(view, BGFX_CLEAR_COLOR, 0x000000ffu, 1.0f, 0);
    const float overlay_config[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    bgfx::setUniform(overlay_config_uniform, overlay_config);
    bgfx::setTransform(model);
    bgfx::setTexture(0, texture_uniform, PresentTransform.Color, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
    bgfx::setVertexBuffer(0, quad);
    // Colour only: the target's alpha is whatever the blended effects and the UI left there, and the
    // phone's compositor (Lomiri) blends the window with the home screen by that alpha. The clear
    // above leaves alpha at 1.
    bgfx::setState(BGFX_STATE_WRITE_RGB);
    bgfx::submit(view, program);
}

// Without the present pass: write alpha 1 over the whole window and leave the colour alone, for the
// same reason as above (the game's blended draws leave alpha below 1).
void Submit_Opaque_Alpha_Pass(bgfx::ProgramHandle program, bgfx::UniformHandle texture_uniform,
    bgfx::UniformHandle overlay_config_uniform, const bgfx::VertexLayout &layout, bgfx::TextureHandle white_texture,
    uint32_t width, uint32_t height)
{
    if ((Present_Transform_Active() && bgfx::isValid(PresentTransform.FrameBuffer)) || !bgfx::isValid(program)
        || !bgfx::isValid(texture_uniform) || !bgfx::isValid(overlay_config_uniform) || !bgfx::isValid(white_texture)
        || width == 0 || height == 0) {
        return;
    }
    if (!bgfx::isValid(OpaqueAlphaQuad)) {
        const PresentVertex vertices[6] = {
            { -1.0f, 1.0f, 0.0f, 0xffffffffu, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 0xffffffffu, 1.0f, 0.0f },
            { -1.0f, -1.0f, 0.0f, 0xffffffffu, 0.0f, 1.0f }, { 1.0f, 1.0f, 0.0f, 0xffffffffu, 1.0f, 0.0f },
            { 1.0f, -1.0f, 0.0f, 0xffffffffu, 1.0f, 1.0f }, { -1.0f, -1.0f, 0.0f, 0xffffffffu, 0.0f, 1.0f },
        };
        OpaqueAlphaQuad = bgfx::createVertexBuffer(bgfx::copy(vertices, sizeof(vertices)), layout);
        if (!bgfx::isValid(OpaqueAlphaQuad)) {
            return;
        }
    }
    const bgfx::ViewId view = Opaque_Alpha_View_Id();
    bgfx::setViewName(view, "OpaqueAlpha");
    bgfx::setViewFrameBuffer(view, BGFX_INVALID_HANDLE);
    bgfx::setViewRect(view, 0, 0, static_cast<uint16_t>(width), static_cast<uint16_t>(height));
    bgfx::setViewTransform(view, IdentityMatrix, IdentityMatrix);
    bgfx::setViewClear(view, BGFX_CLEAR_NONE);
    const float overlay_config[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    bgfx::setUniform(overlay_config_uniform, overlay_config);
    bgfx::setTransform(IdentityMatrix);
    bgfx::setTexture(0, texture_uniform, white_texture, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
    bgfx::setVertexBuffer(0, OpaqueAlphaQuad);
    bgfx::setState(BGFX_STATE_WRITE_A);
    bgfx::submit(view, program);
}

uint16_t Get_Current_Frame_Buffer_Index()
{
    const bgfx::FrameBufferHandle frame_buffer = Get_Current_Frame_Buffer();
    return bgfx::isValid(frame_buffer) ? frame_buffer.idx : InvalidFrameBufferIndex;
}

void Set_Current_Render_Target(TextureClass *texture)
{
    if (texture == CurrentRenderTargetTexture) {
        return;
    }

    if (texture != nullptr) {
        texture->Add_Ref();
    }

    Release_Texture_Reference(CurrentRenderTargetTexture);
    CurrentRenderTargetTexture = texture;
}

void Capture_Current_Render_Target(QueuedOverlaySubmission &queued)
{
    queued.FrameBufferTexture = CurrentRenderTargetTexture;
    if (queued.FrameBufferTexture != nullptr) {
        queued.FrameBufferTexture->Add_Ref();
    }
}

void Destroy_Deferred_Texture_Handles()
{
    if (!BgfxRenderer::Is_Initted()) {
        DeferredTextureDestroys.clear();
        return;
    }

    for (bgfx::TextureHandle handle : DeferredTextureDestroys) {
        if (bgfx::isValid(handle)) {
            bgfx::destroy(handle);
        }
    }

    DeferredTextureDestroys.clear();
}

const RendererDescriptor *Find_Renderer_Descriptor(bgfx::RendererType::Enum renderer_type)
{
    for (const RendererDescriptor &descriptor : RendererDescriptors) {
        if (descriptor.Type == renderer_type) {
            return &descriptor;
        }
    }

    return nullptr;
}

std::string Normalize_Renderer_Name(const char *renderer_name)
{
    std::string normalized;
    if (renderer_name == nullptr) {
        return normalized;
    }

    for (const unsigned char character : std::string(renderer_name)) {
        if (std::isalnum(character) != 0) {
            normalized.push_back(static_cast<char>(std::tolower(character)));
        }
    }

    return normalized;
}

bool Try_Parse_Renderer_Name(const char *renderer_name, bgfx::RendererType::Enum &renderer_type)
{
    const std::string normalized = Normalize_Renderer_Name(renderer_name);
    if (normalized.empty() || normalized == "auto" || normalized == "default") {
        renderer_type = bgfx::RendererType::Count;
        return true;
    }

    if (normalized == "d3d11" || normalized == "direct3d11" || normalized == "dx11" || normalized == "directx11") {
        renderer_type = bgfx::RendererType::Direct3D11;
        return true;
    }

    if (normalized == "d3d12" || normalized == "direct3d12" || normalized == "dx12" || normalized == "directx12") {
        renderer_type = bgfx::RendererType::Direct3D12;
        return true;
    }

    if (normalized == "metal") {
        renderer_type = bgfx::RendererType::Metal;
        return true;
    }

    if (normalized == "gles" || normalized == "opengles" || normalized == "gles3" || normalized == "opengles3") {
        renderer_type = bgfx::RendererType::OpenGLES;
        return true;
    }

    if (normalized == "gl" || normalized == "opengl") {
        renderer_type = bgfx::RendererType::OpenGL;
        return true;
    }

    if (normalized == "vk" || normalized == "vulkan") {
        renderer_type = bgfx::RendererType::Vulkan;
        return true;
    }

    if (normalized == "webgpu" || normalized == "wgpu") {
        renderer_type = bgfx::RendererType::WebGPU;
        return true;
    }

    return false;
}

enum class LinuxWindowSystem
{
    Unknown,
    Wayland,
    X11,
};

LinuxWindowSystem Detect_Linux_Window_System()
{
    if (const char *video_driver = SDL_GetCurrentVideoDriver(); video_driver != nullptr) {
        if (std::strcmp(video_driver, "wayland") == 0) {
            return LinuxWindowSystem::Wayland;
        }

        if (std::strcmp(video_driver, "x11") == 0) {
            return LinuxWindowSystem::X11;
        }
    }

    if (const char *wayland_display = SDL_getenv("WAYLAND_DISPLAY"); wayland_display != nullptr && wayland_display[0] != '\0') {
        return LinuxWindowSystem::Wayland;
    }

    if (const char *session_type = SDL_getenv("XDG_SESSION_TYPE"); session_type != nullptr) {
        if (std::strcmp(session_type, "wayland") == 0) {
            return LinuxWindowSystem::Wayland;
        }

        if (std::strcmp(session_type, "x11") == 0) {
            return LinuxWindowSystem::X11;
        }
    }

    if (const char *display = SDL_getenv("DISPLAY"); display != nullptr && display[0] != '\0') {
        return LinuxWindowSystem::X11;
    }

    return LinuxWindowSystem::Unknown;
}

bool Is_Renderer_Sensible_For_Platform(bgfx::RendererType::Enum renderer_type)
{
    const char *platform = SDL_GetPlatform();
    if (platform == nullptr) {
        platform = "";
    }

    if (std::strcmp(platform, "Emscripten") == 0) {
        return renderer_type == bgfx::RendererType::OpenGLES
            || renderer_type == bgfx::RendererType::WebGPU;
    }

    if (std::strcmp(platform, "Windows") == 0) {
        return renderer_type == bgfx::RendererType::Direct3D11
            || renderer_type == bgfx::RendererType::Direct3D12
            || renderer_type == bgfx::RendererType::OpenGL
            || renderer_type == bgfx::RendererType::Vulkan;
    }

    if (std::strcmp(platform, "Linux") == 0) {
        switch (Detect_Linux_Window_System()) {
        case LinuxWindowSystem::Wayland:
            return renderer_type == bgfx::RendererType::OpenGL
                || renderer_type == bgfx::RendererType::OpenGLES
                || renderer_type == bgfx::RendererType::Vulkan;
        case LinuxWindowSystem::X11:
            return renderer_type == bgfx::RendererType::Vulkan;
        case LinuxWindowSystem::Unknown:
        default:
            return renderer_type == bgfx::RendererType::Vulkan;
        }
    }

    if (std::strcmp(platform, "macOS") == 0
        || std::strcmp(platform, "Mac OS X") == 0
        || std::strcmp(platform, "iOS") == 0
        || std::strcmp(platform, "tvOS") == 0
        || std::strcmp(platform, "visionOS") == 0) {
        return renderer_type == bgfx::RendererType::Metal
            || renderer_type == bgfx::RendererType::OpenGL;
    }

    return Find_Renderer_Descriptor(renderer_type) != nullptr;
}

std::vector<bgfx::RendererType::Enum> Get_Supported_Renderers()
{
    std::vector<bgfx::RendererType::Enum> supported_renderers;
    bgfx::RendererType::Enum renderers[bgfx::RendererType::Count] = {};
    const uint8_t renderer_count = bgfx::getSupportedRenderers(bgfx::RendererType::Count, renderers);
    supported_renderers.reserve(renderer_count);

    for (const RendererDescriptor &descriptor : RendererDescriptors) {
        for (uint8_t renderer_index = 0; renderer_index < renderer_count; ++renderer_index) {
            if (renderers[renderer_index] == descriptor.Type && Is_Renderer_Sensible_For_Platform(descriptor.Type)) {
                supported_renderers.push_back(descriptor.Type);
                break;
            }
        }
    }

    return supported_renderers;
}

bool Is_Renderer_Supported(bgfx::RendererType::Enum renderer_type)
{
    const std::vector<bgfx::RendererType::Enum> supported_renderers = Get_Supported_Renderers();
    return std::find(supported_renderers.begin(), supported_renderers.end(), renderer_type) != supported_renderers.end();
}

std::string Join_Supported_Renderer_Names()
{
    std::string names = "auto";
    const std::vector<bgfx::RendererType::Enum> supported_renderers = Get_Supported_Renderers();
    for (const bgfx::RendererType::Enum renderer_type : supported_renderers) {
        const RendererDescriptor *descriptor = Find_Renderer_Descriptor(renderer_type);
        if (descriptor == nullptr) {
            continue;
        }

        names += ", ";
        names += descriptor->OptionName;
    }

    return names;
}

void Clear_Overlay_Submission_Queue();
void Flush_Overlay_Submission_Queue();
uint16_t Prepare_Overlay_View_For_Target(bgfx::FrameBufferHandle frame_buffer, std::uint32_t width, std::uint32_t height);

bool Is_Window_Fullscreen(SDL_Window *window)
{
    return window != nullptr && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
}

int Convert_Pixel_Size_To_Window_Size(int pixel_size, int current_pixel_size, int current_window_size, float fallback_density)
{
    float density = fallback_density;
    if (current_pixel_size > 0 && current_window_size > 0) {
        density = static_cast<float>(current_pixel_size) / static_cast<float>(current_window_size);
    }

    if (!(density > 0.0f)) {
        density = 1.0f;
    }

    return std::max(1, static_cast<int>(std::lround(static_cast<float>(pixel_size) / density)));
}

bool Resize_Window_For_Pixel_Size(SDL_Window *window, uint32_t pixel_width, uint32_t pixel_height)
{
    if (window == nullptr || pixel_width == 0 || pixel_height == 0) {
        return false;
    }

    int current_window_width = 0;
    int current_window_height = 0;
    SDL_GetWindowSize(window, &current_window_width, &current_window_height);

    int current_pixel_width = 0;
    int current_pixel_height = 0;
    if (!SDL_GetWindowSizeInPixels(window, &current_pixel_width, &current_pixel_height) ||
        current_pixel_width <= 0 ||
        current_pixel_height <= 0) {
        current_pixel_width = current_window_width;
        current_pixel_height = current_window_height;
    }

    float pixel_density = SDL_GetWindowPixelDensity(window);
    if (!(pixel_density > 0.0f)) {
        pixel_density = 1.0f;
    }

    const int requested_window_width = Convert_Pixel_Size_To_Window_Size(
        static_cast<int>(pixel_width),
        current_pixel_width,
        current_window_width,
        pixel_density);
    const int requested_window_height = Convert_Pixel_Size_To_Window_Size(
        static_cast<int>(pixel_height),
        current_pixel_height,
        current_window_height,
        pixel_density);

    return SDL_SetWindowSize(window, requested_window_width, requested_window_height);
}

bool Matrices_Are_Equal(const Matrix4 &a, const Matrix4 &b)
{
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            if (a[row][column] != b[row][column]) {
                return false;
            }
        }
    }
    return true;
}

float Decode_Dword_Float(unsigned value)
{
    float decoded = 0.0f;
    std::memcpy(&decoded, &value, sizeof(decoded));
    return decoded;
}

void Reset_Frame_View_Allocation()
{
    if (ConfiguredViewValid) {
        WWPerfMonClass::Record_Scene_View_Flush();
    }
    CurrentMainViewId = FirstDynamicViewId;
    NextDynamicViewId = FirstDynamicViewId;
    ConfiguredViewValid = false;
}

void Invalidate_Configured_Views()
{
    if (ConfiguredViewValid) {
        WWPerfMonClass::Record_Scene_View_Flush();
    }
    ConfiguredViewValid = false;
}

void Reset_Default_Viewport(uint32_t width, uint32_t height)
{
    PendingViewportX = 0;
    PendingViewportY = 0;
    PendingViewportWidth = width;
    PendingViewportHeight = height;
}

void Reset_Frame_State(uint32_t width, uint32_t height)
{
    Reset_Frame_View_Allocation();
    Reset_Default_Viewport(width, height);
}

uint16_t Acquire_View(bgfx::ViewMode::Enum mode, const char *name)
{
    // ubuntu-touch: the last two views belong to the present / opaque-alpha passes; a frame that
    // runs out of views shares the last game view instead of overflowing bgfx's view table.
    if (NextDynamicViewId >= Present_View_Id()) {
        NextDynamicViewId = static_cast<uint16_t>(Present_View_Id() - 1u);
    }
    const uint16_t view_id = NextDynamicViewId++;
    WWPerfMonClass::Record_Scene_View_Allocation();
    bgfx::setViewName(view_id, name);
    bgfx::setViewMode(view_id, mode);
    bgfx::setViewFrameBuffer(view_id, Get_Current_Frame_Buffer());
    bgfx::setViewRect(
        view_id,
        static_cast<uint16_t>(PendingViewportX),
        static_cast<uint16_t>(PendingViewportY),
        static_cast<uint16_t>(PendingViewportWidth),
        static_cast<uint16_t>(PendingViewportHeight));
    bgfx::setViewClear(view_id, 0, 0, 1.0f, 0);
    return view_id;
}

Matrix4 Build_Bgfx_Projection(const Matrix4 &projection)
{
    const bgfx::Caps *caps = bgfx::getCaps();
    if (caps == nullptr || !caps->homogeneousDepth) {
        return projection;
    }

    Matrix4 adjusted = projection;
    for (int column = 0; column < 4; ++column) {
        adjusted[2][column] = 2.0f * projection[2][column] - projection[3][column];
    }
    return adjusted;
}

uint16_t Configure_View(const Matrix4 &view, const Matrix4 &projection, bgfx::ViewMode::Enum mode)
{
    if (ConfiguredViewValid &&
        Matrices_Are_Equal(ConfiguredView.View, view) &&
        Matrices_Are_Equal(ConfiguredView.Projection, projection) &&
        ConfiguredView.FrameBufferIndex == Get_Current_Frame_Buffer_Index() &&
        ConfiguredView.ViewportX == PendingViewportX &&
        ConfiguredView.ViewportY == PendingViewportY &&
        ConfiguredView.ViewportWidth == PendingViewportWidth &&
        ConfiguredView.ViewportHeight == PendingViewportHeight &&
        ConfiguredView.Mode == mode) {
        CurrentMainViewId = ConfiguredView.ViewId;
        return ConfiguredView.ViewId;
    }

    const uint16_t view_id = Acquire_View(mode, "Scene");
    const Matrix4 bgfx_view = view.Transpose();
    const Matrix4 bgfx_projection = Build_Bgfx_Projection(projection).Transpose();
    bgfx::setViewTransform(view_id, &bgfx_view[0][0], &bgfx_projection[0][0]);
    ConfiguredView = {
        view,
        projection,
        Get_Current_Frame_Buffer_Index(),
        static_cast<uint16_t>(PendingViewportX),
        static_cast<uint16_t>(PendingViewportY),
        static_cast<uint16_t>(PendingViewportWidth),
        static_cast<uint16_t>(PendingViewportHeight),
        view_id,
        mode};
    ConfiguredViewValid = true;
    CurrentMainViewId = view_id;
    return view_id;
}

bool Write_BGRA_TGA(const char *file_path, uint32_t width, uint32_t height, uint32_t pitch, const void *data, bool yflip)
{
    if (file_path == nullptr || *file_path == '\0' || data == nullptr || width == 0 || height == 0 || pitch < width * 4u) {
        return false;
    }

    RawFileClass file(file_path);
    if (!file.Create() || !file.Open(FileClass::WRITE)) {
        return false;
    }

    uint8_t header[18] = {};
    header[2] = 2;
    header[12] = static_cast<uint8_t>(width & 0xffu);
    header[13] = static_cast<uint8_t>((width >> 8) & 0xffu);
    header[14] = static_cast<uint8_t>(height & 0xffu);
    header[15] = static_cast<uint8_t>((height >> 8) & 0xffu);
    header[16] = 32;
    header[17] = 8 | 0x20;

    if (file.Write(header, sizeof(header)) != static_cast<int>(sizeof(header))) {
        file.Close();
        return false;
    }

    const uint8_t *source = static_cast<const uint8_t *>(data);
    const int row_bytes = static_cast<int>(width * 4u);

    for (uint32_t row = 0; row < height; ++row) {
        const uint32_t source_row = yflip ? (height - 1u - row) : row;
        if (file.Write(source + source_row * pitch, row_bytes) != row_bytes) {
            file.Close();
            return false;
        }
    }

    file.Close();
    return true;
}

uint32_t Get_Reset_Flags()
{
    std::lock_guard<std::mutex> lock(MovieCaptureMutex);
    uint32_t flags = 0u;
    if (WW3D::Get_Ext_Swap_Interval() != 0) {
        flags |= BGFX_RESET_VSYNC;
    }
    if (MovieCaptureActive) {
        flags |= BGFX_RESET_CAPTURE;
    }
    return flags;
}

bool Convert_Capture_Frame_To_BGRA8(
    bgfx::TextureFormat::Enum format,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    const void *data,
    CapturedMovieFrame &frame)
{
    if (data == nullptr || width == 0 || height == 0) {
        return false;
    }

    const uint8_t *source = static_cast<const uint8_t *>(data);
    frame.Width = width;
    frame.Height = height;

    switch (format) {
    case bgfx::TextureFormat::BGRA8:
        frame.Pitch = pitch;
        frame.Pixels.assign(source, source + static_cast<size_t>(pitch) * height);
        return true;

    case bgfx::TextureFormat::RGBA8:
        frame.Pitch = width * 4u;
        frame.Pixels.resize(static_cast<size_t>(frame.Pitch) * height);
        for (uint32_t row = 0; row < height; ++row) {
            const uint8_t *src_row = source + static_cast<size_t>(row) * pitch;
            uint8_t *dst_row = frame.Pixels.data() + static_cast<size_t>(row) * frame.Pitch;
            for (uint32_t column = 0; column < width; ++column) {
                const uint8_t *src_pixel = src_row + column * 4u;
                uint8_t *dst_pixel = dst_row + column * 4u;
                dst_pixel[0] = src_pixel[2];
                dst_pixel[1] = src_pixel[1];
                dst_pixel[2] = src_pixel[0];
                dst_pixel[3] = src_pixel[3];
            }
        }
        return true;

    case bgfx::TextureFormat::RGB8:
        frame.Pitch = width * 4u;
        frame.Pixels.resize(static_cast<size_t>(frame.Pitch) * height);
        for (uint32_t row = 0; row < height; ++row) {
            const uint8_t *src_row = source + static_cast<size_t>(row) * pitch;
            uint8_t *dst_row = frame.Pixels.data() + static_cast<size_t>(row) * frame.Pitch;
            for (uint32_t column = 0; column < width; ++column) {
                const uint8_t *src_pixel = src_row + column * 3u;
                uint8_t *dst_pixel = dst_row + column * 4u;
                dst_pixel[0] = src_pixel[2];
                dst_pixel[1] = src_pixel[1];
                dst_pixel[2] = src_pixel[0];
                dst_pixel[3] = 0xffu;
            }
        }
        return true;

    default:
        return false;
    }
}

std::string Build_Movie_Frame_Path(const std::string &base_path, uint32_t frame_index)
{
    char path[512];
    std::snprintf(path, sizeof(path), "%s%06u.tga", base_path.c_str(), frame_index);
    return std::string(path);
}

class BgfxCallback final : public bgfx::CallbackI
{
public:
    void fatal(const char *file_path, uint16_t line, bgfx::Fatal::Enum code, const char *message) override
    {
        WWDEBUG_SAY(("bgfx fatal at %s:%u code=%u message=%s\n",
            file_path != nullptr ? file_path : "<unknown>",
            static_cast<unsigned>(line),
            static_cast<unsigned>(code),
            message != nullptr ? message : "<none>"));

        if (code != bgfx::Fatal::DebugCheck) {
            std::abort();
        }
    }

    void traceVargs(const char *file_path, uint16_t line, const char *format, va_list arg_list) override
    {
        (void)file_path;
        (void)line;
        (void)format;
        (void)arg_list;
    }

    void profilerBegin(const char *, uint32_t, const char *, uint16_t) override {}
    void profilerBeginLiteral(const char *, uint32_t, const char *, uint16_t) override {}
    void profilerEnd() override {}
    uint32_t cacheReadSize(uint64_t) override { return 0; }
    bool cacheRead(uint64_t, void *, uint32_t) override { return false; }
    void cacheWrite(uint64_t, const void *, uint32_t) override {}

    void screenShot(
        const char *file_path,
        uint32_t width,
        uint32_t height,
        uint32_t pitch,
        bgfx::TextureFormat::Enum format,
        const void *data,
        uint32_t,
        bool yflip) override
    {
        // ubuntu-touch: OpenGL (ES) reads back RGBA8 and says so; the TGA wants BGRA. An absolute
        // path is written as it is (test tools ask for e.g. /home/phablet/ggc/ren-live.tga), any
        // other path goes to the game's user folder as before.
        bool saved = false;
        if (file_path != nullptr && file_path[0] == '/' && data != nullptr && width > 0 && height > 0 && pitch >= width * 4u) {
            FILE *out = std::fopen(file_path, "wb");
            if (out != nullptr) {
                uint8_t header[18] = {};
                header[2] = 2;
                header[12] = static_cast<uint8_t>(width & 0xffu);
                header[13] = static_cast<uint8_t>((width >> 8) & 0xffu);
                header[14] = static_cast<uint8_t>(height & 0xffu);
                header[15] = static_cast<uint8_t>((height >> 8) & 0xffu);
                header[16] = 32;
                header[17] = 8 | 0x20;
                bool ok = std::fwrite(header, 1, sizeof(header), out) == sizeof(header);
                std::vector<uint8_t> row(width * 4u);
                const uint8_t *source = static_cast<const uint8_t *>(data);
                for (uint32_t y = 0; ok && y < height; ++y) {
                    const uint8_t *line = source + (yflip ? (height - 1u - y) : y) * pitch;
                    std::memcpy(row.data(), line, row.size());
                    if (format == bgfx::TextureFormat::RGBA8) {
                        for (uint32_t x = 0; x < width; ++x) {
                            std::swap(row[x * 4u], row[x * 4u + 2u]);
                        }
                    }
                    ok = std::fwrite(row.data(), 1, row.size(), out) == row.size();
                }
                saved = (std::fclose(out) == 0) && ok;
            }
        } else if (format == bgfx::TextureFormat::RGBA8 && data != nullptr && pitch >= width * 4u) {
            std::vector<uint8_t> converted(static_cast<size_t>(pitch) * height);
            std::memcpy(converted.data(), data, converted.size());
            for (uint32_t y = 0; y < height; ++y) {
                uint8_t *line = converted.data() + static_cast<size_t>(y) * pitch;
                for (uint32_t x = 0; x < width; ++x) {
                    std::swap(line[x * 4u], line[x * 4u + 2u]);
                }
            }
            saved = Write_BGRA_TGA(file_path, width, height, pitch, converted.data(), yflip);
        } else {
            saved = Write_BGRA_TGA(file_path, width, height, pitch, data, yflip);
        }
        WWDEBUG_SAY(("bgfx screenshot %s %ux%u %s\n",
            file_path != nullptr ? file_path : "<null>",
            static_cast<unsigned>(width),
            static_cast<unsigned>(height),
            saved ? "saved" : "failed"));
    }

    void captureBegin(
        uint32_t width,
        uint32_t height,
        uint32_t pitch,
        bgfx::TextureFormat::Enum format,
        bool yflip) override
    {
        std::lock_guard<std::mutex> lock(MovieCaptureMutex);
        LatestMovieFrame = {};
        LatestMovieFrame.Width = width;
        LatestMovieFrame.Height = height;
        LatestMovieFrame.Pitch = pitch;
        LatestMovieFrame.YFlip = yflip;
        MovieCaptureFormat = format;
        MovieCaptureConfigured = true;
    }

    void captureEnd() override
    {
        std::lock_guard<std::mutex> lock(MovieCaptureMutex);
        MovieCaptureConfigured = false;
        MovieCaptureFormat = bgfx::TextureFormat::Count;
        LatestMovieFrame = {};
    }

    void captureFrame(const void *data, uint32_t) override
    {
        std::lock_guard<std::mutex> lock(MovieCaptureMutex);
        if (!MovieCaptureActive || !MovieCaptureConfigured) {
            return;
        }

        CapturedMovieFrame frame;
        frame.Width = LatestMovieFrame.Width;
        frame.Height = LatestMovieFrame.Height;
        frame.Pitch = LatestMovieFrame.Pitch;
        frame.YFlip = LatestMovieFrame.YFlip;
        if (!Convert_Capture_Frame_To_BGRA8(MovieCaptureFormat, frame.Width, frame.Height, frame.Pitch, data, frame)) {
            WWDEBUG_SAY(("bgfx movie capture skipped unsupported format %u\n", static_cast<unsigned>(MovieCaptureFormat)));
            return;
        }

        frame.Sequence = ++MovieCaptureSequence;
        LatestMovieFrame = std::move(frame);
    }
};

BgfxCallback Callback;

void Configure_Auto_Screenshot()
{
    AutoScreenshotEnabled = false;
    AutoScreenshotRequested = false;
    AutoScreenshotDelayMs = 0;
    AutoScreenshotStartTicks = 0;
    AutoScreenshotPath.clear();

    const char *delay_value = std::getenv("RENEGADE_BGFX_SCREENSHOT_AFTER_MS");
    if (delay_value == nullptr || *delay_value == '\0') {
        return;
    }

    char *end = nullptr;
    const unsigned long parsed_delay = std::strtoul(delay_value, &end, 10);
    if (end == delay_value || (end != nullptr && *end != '\0')) {
        WWDEBUG_SAY(("BgfxRenderer invalid RENEGADE_BGFX_SCREENSHOT_AFTER_MS value '%s'\n", delay_value));
        return;
    }

    const char *path_value = std::getenv("RENEGADE_BGFX_SCREENSHOT_PATH");
    AutoScreenshotPath = (path_value != nullptr && *path_value != '\0') ? path_value : "BgfxScreenShot.tga";
    AutoScreenshotDelayMs = static_cast<uint32_t>(parsed_delay);
    AutoScreenshotStartTicks = static_cast<uint32_t>(SDL_GetTicks() & 0xffffffffu);
    AutoScreenshotEnabled = true;
}

void Maybe_Request_Auto_Screenshot()
{
    if (!AutoScreenshotEnabled || AutoScreenshotRequested) {
        return;
    }

    const uint32_t now = static_cast<uint32_t>(SDL_GetTicks() & 0xffffffffu);
    if ((now - AutoScreenshotStartTicks) < AutoScreenshotDelayMs) {
        return;
    }

    BgfxRenderer::Request_Screen_Shot(AutoScreenshotPath.c_str());
    AutoScreenshotRequested = true;
}

const char *Get_Shader_Profile_Directory()
{
    switch (bgfx::getRendererType()) {
    case bgfx::RendererType::Direct3D11:
    case bgfx::RendererType::Direct3D12:
        return "dxbc";
    case bgfx::RendererType::Metal:
        return "metal";
    case bgfx::RendererType::OpenGLES:
        return "essl";
    case bgfx::RendererType::OpenGL:
        return "glsl";
    case bgfx::RendererType::Vulkan:
        return "spirv";
    case bgfx::RendererType::WebGPU:
        return "wgsl";
    default:
        return "spirv";
    }
}

uint64_t Convert_Blend_Factor(ShaderClass::SrcBlendFuncType factor)
{
    switch (factor) {
    case ShaderClass::SRCBLEND_ZERO:
        return BGFX_STATE_BLEND_ZERO;
    case ShaderClass::SRCBLEND_ONE:
        return BGFX_STATE_BLEND_ONE;
    case ShaderClass::SRCBLEND_SRC_ALPHA:
        return BGFX_STATE_BLEND_SRC_ALPHA;
    case ShaderClass::SRCBLEND_ONE_MINUS_SRC_ALPHA:
        return BGFX_STATE_BLEND_INV_SRC_ALPHA;
    default:
        return BGFX_STATE_BLEND_ONE;
    }
}

uint64_t Convert_Blend_Factor(D3DBLEND factor)
{
    switch (factor) {
    case D3DBLEND_ZERO:
        return BGFX_STATE_BLEND_ZERO;
    case D3DBLEND_ONE:
        return BGFX_STATE_BLEND_ONE;
    case D3DBLEND_SRCCOLOR:
        return BGFX_STATE_BLEND_SRC_COLOR;
    case D3DBLEND_INVSRCCOLOR:
        return BGFX_STATE_BLEND_INV_SRC_COLOR;
    case D3DBLEND_SRCALPHA:
    case D3DBLEND_BOTHSRCALPHA:
        return BGFX_STATE_BLEND_SRC_ALPHA;
    case D3DBLEND_INVSRCALPHA:
    case D3DBLEND_BOTHINVSRCALPHA:
        return BGFX_STATE_BLEND_INV_SRC_ALPHA;
    case D3DBLEND_DESTALPHA:
        return BGFX_STATE_BLEND_DST_ALPHA;
    case D3DBLEND_INVDESTALPHA:
        return BGFX_STATE_BLEND_INV_DST_ALPHA;
    case D3DBLEND_DESTCOLOR:
        return BGFX_STATE_BLEND_DST_COLOR;
    case D3DBLEND_INVDESTCOLOR:
        return BGFX_STATE_BLEND_INV_DST_COLOR;
    case D3DBLEND_SRCALPHASAT:
        return BGFX_STATE_BLEND_SRC_ALPHA_SAT;
    default:
        return BGFX_STATE_BLEND_ONE;
    }
}

uint64_t Convert_Blend_Factor(ShaderClass::DstBlendFuncType factor)
{
    switch (factor) {
    case ShaderClass::DSTBLEND_ZERO:
        return BGFX_STATE_BLEND_ZERO;
    case ShaderClass::DSTBLEND_ONE:
        return BGFX_STATE_BLEND_ONE;
    case ShaderClass::DSTBLEND_SRC_COLOR:
        return BGFX_STATE_BLEND_SRC_COLOR;
    case ShaderClass::DSTBLEND_ONE_MINUS_SRC_COLOR:
        return BGFX_STATE_BLEND_INV_SRC_COLOR;
    case ShaderClass::DSTBLEND_SRC_ALPHA:
        return BGFX_STATE_BLEND_SRC_ALPHA;
    case ShaderClass::DSTBLEND_ONE_MINUS_SRC_ALPHA:
        return BGFX_STATE_BLEND_INV_SRC_ALPHA;
    default:
        return BGFX_STATE_BLEND_ZERO;
    }
}

uint64_t Convert_Blend_Equation(D3DBLENDOP operation)
{
    switch (operation) {
    case D3DBLENDOP_SUBTRACT:
        return BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_SUB);
    case D3DBLENDOP_REVSUBTRACT:
        return BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB);
    case D3DBLENDOP_MIN:
        return BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_MIN);
    case D3DBLENDOP_MAX:
        return BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_MAX);
    case D3DBLENDOP_ADD:
    default:
        return BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_ADD);
    }
}

uint64_t Convert_Depth_Test(ShaderClass::DepthCompareType compare)
{
    switch (compare) {
    case ShaderClass::PASS_NEVER:
        return BGFX_STATE_DEPTH_TEST_NEVER;
    case ShaderClass::PASS_LESS:
        return BGFX_STATE_DEPTH_TEST_LESS;
    case ShaderClass::PASS_EQUAL:
        return BGFX_STATE_DEPTH_TEST_EQUAL;
    case ShaderClass::PASS_LEQUAL:
        return BGFX_STATE_DEPTH_TEST_LEQUAL;
    case ShaderClass::PASS_GREATER:
        return BGFX_STATE_DEPTH_TEST_GREATER;
    case ShaderClass::PASS_NOTEQUAL:
        return BGFX_STATE_DEPTH_TEST_NOTEQUAL;
    case ShaderClass::PASS_GEQUAL:
        return BGFX_STATE_DEPTH_TEST_GEQUAL;
    case ShaderClass::PASS_ALWAYS:
        return BGFX_STATE_DEPTH_TEST_ALWAYS;
    default:
        return BGFX_STATE_DEPTH_TEST_LEQUAL;
    }
}

uint64_t Convert_Depth_Test(D3DCMPFUNC compare)
{
    switch (compare) {
    case D3DCMP_NEVER:
        return BGFX_STATE_DEPTH_TEST_NEVER;
    case D3DCMP_LESS:
        return BGFX_STATE_DEPTH_TEST_LESS;
    case D3DCMP_EQUAL:
        return BGFX_STATE_DEPTH_TEST_EQUAL;
    case D3DCMP_LESSEQUAL:
        return BGFX_STATE_DEPTH_TEST_LEQUAL;
    case D3DCMP_GREATER:
        return BGFX_STATE_DEPTH_TEST_GREATER;
    case D3DCMP_NOTEQUAL:
        return BGFX_STATE_DEPTH_TEST_NOTEQUAL;
    case D3DCMP_GREATEREQUAL:
        return BGFX_STATE_DEPTH_TEST_GEQUAL;
    case D3DCMP_ALWAYS:
    default:
        return BGFX_STATE_DEPTH_TEST_ALWAYS;
    }
}

uint32_t Convert_Stencil_Test(D3DCMPFUNC compare)
{
    switch (compare) {
    case D3DCMP_NEVER:
        return BGFX_STENCIL_TEST_NEVER;
    case D3DCMP_LESS:
        return BGFX_STENCIL_TEST_LESS;
    case D3DCMP_EQUAL:
        return BGFX_STENCIL_TEST_EQUAL;
    case D3DCMP_LESSEQUAL:
        return BGFX_STENCIL_TEST_LEQUAL;
    case D3DCMP_GREATER:
        return BGFX_STENCIL_TEST_GREATER;
    case D3DCMP_NOTEQUAL:
        return BGFX_STENCIL_TEST_NOTEQUAL;
    case D3DCMP_GREATEREQUAL:
        return BGFX_STENCIL_TEST_GEQUAL;
    case D3DCMP_ALWAYS:
    default:
        return BGFX_STENCIL_TEST_ALWAYS;
    }
}

uint32_t Convert_Stencil_Fail_Operation(D3DSTENCILOP operation)
{
    switch (operation) {
    case D3DSTENCILOP_ZERO:
        return BGFX_STENCIL_OP_FAIL_S_ZERO;
    case D3DSTENCILOP_REPLACE:
        return BGFX_STENCIL_OP_FAIL_S_REPLACE;
    case D3DSTENCILOP_INCRSAT:
        return BGFX_STENCIL_OP_FAIL_S_INCRSAT;
    case D3DSTENCILOP_DECRSAT:
        return BGFX_STENCIL_OP_FAIL_S_DECRSAT;
    case D3DSTENCILOP_INVERT:
        return BGFX_STENCIL_OP_FAIL_S_INVERT;
    case D3DSTENCILOP_INCR:
        return BGFX_STENCIL_OP_FAIL_S_INCR;
    case D3DSTENCILOP_DECR:
        return BGFX_STENCIL_OP_FAIL_S_DECR;
    case D3DSTENCILOP_KEEP:
    default:
        return BGFX_STENCIL_OP_FAIL_S_KEEP;
    }
}

uint32_t Convert_Stencil_Depth_Fail_Operation(D3DSTENCILOP operation)
{
    switch (operation) {
    case D3DSTENCILOP_ZERO:
        return BGFX_STENCIL_OP_FAIL_Z_ZERO;
    case D3DSTENCILOP_REPLACE:
        return BGFX_STENCIL_OP_FAIL_Z_REPLACE;
    case D3DSTENCILOP_INCRSAT:
        return BGFX_STENCIL_OP_FAIL_Z_INCRSAT;
    case D3DSTENCILOP_DECRSAT:
        return BGFX_STENCIL_OP_FAIL_Z_DECRSAT;
    case D3DSTENCILOP_INVERT:
        return BGFX_STENCIL_OP_FAIL_Z_INVERT;
    case D3DSTENCILOP_INCR:
        return BGFX_STENCIL_OP_FAIL_Z_INCR;
    case D3DSTENCILOP_DECR:
        return BGFX_STENCIL_OP_FAIL_Z_DECR;
    case D3DSTENCILOP_KEEP:
    default:
        return BGFX_STENCIL_OP_FAIL_Z_KEEP;
    }
}

uint32_t Convert_Stencil_Pass_Operation(D3DSTENCILOP operation)
{
    switch (operation) {
    case D3DSTENCILOP_ZERO:
        return BGFX_STENCIL_OP_PASS_Z_ZERO;
    case D3DSTENCILOP_REPLACE:
        return BGFX_STENCIL_OP_PASS_Z_REPLACE;
    case D3DSTENCILOP_INCRSAT:
        return BGFX_STENCIL_OP_PASS_Z_INCRSAT;
    case D3DSTENCILOP_DECRSAT:
        return BGFX_STENCIL_OP_PASS_Z_DECRSAT;
    case D3DSTENCILOP_INVERT:
        return BGFX_STENCIL_OP_PASS_Z_INVERT;
    case D3DSTENCILOP_INCR:
        return BGFX_STENCIL_OP_PASS_Z_INCR;
    case D3DSTENCILOP_DECR:
        return BGFX_STENCIL_OP_PASS_Z_DECR;
    case D3DSTENCILOP_KEEP:
    default:
        return BGFX_STENCIL_OP_PASS_Z_KEEP;
    }
}

unsigned Resolve_Render_State(D3DRENDERSTATETYPE state, unsigned default_value)
{
    const unsigned value = DX8Wrapper::Get_DX8_Render_State(state);
    return value != kUnsetRenderState ? value : default_value;
}

bool Resolve_Render_State_Bool(D3DRENDERSTATETYPE state, bool default_value)
{
    return Resolve_Render_State(state, default_value ? TRUE : FALSE) != FALSE;
}

uint32_t Build_Stencil_State()
{
    if (!Resolve_Render_State_Bool(D3DRS_STENCILENABLE, false)) {
        return BGFX_STENCIL_NONE;
    }

    const unsigned reference = Resolve_Render_State(D3DRS_STENCILREF, 0u) & 0xffu;
    const unsigned read_mask = Resolve_Render_State(D3DRS_STENCILMASK, 0xffu) & 0xffu;
    return Convert_Stencil_Test(static_cast<D3DCMPFUNC>(Resolve_Render_State(D3DRS_STENCILFUNC, D3DCMP_ALWAYS)))
        | BGFX_STENCIL_FUNC_REF(reference)
        | BGFX_STENCIL_FUNC_RMASK(read_mask)
        | Convert_Stencil_Fail_Operation(static_cast<D3DSTENCILOP>(Resolve_Render_State(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP)))
        | Convert_Stencil_Depth_Fail_Operation(static_cast<D3DSTENCILOP>(Resolve_Render_State(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP)))
        | Convert_Stencil_Pass_Operation(static_cast<D3DSTENCILOP>(Resolve_Render_State(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP)));
}

bool Query_Native_Window(SDL_Window *window, bgfx::PlatformData &platform_data)
{
    if (window == nullptr) {
        return false;
    }

    platform_data.type = bgfx::NativeWindowHandleType::Default;

#ifdef __EMSCRIPTEN__
    const SDL_PropertiesID window_properties = SDL_GetWindowProperties(window);
    const char *canvas_id = "#canvas";
    if (window_properties != 0) {
        canvas_id = SDL_GetStringProperty(window_properties, SDL_PROP_WINDOW_EMSCRIPTEN_CANVAS_ID_STRING, "#canvas");
    }
    if (canvas_id == nullptr || canvas_id[0] == '\0') {
        canvas_id = "#canvas";
    }

    platform_data.nwh = const_cast<char *>(canvas_id);
    platform_data.type = bgfx::NativeWindowHandleType::Default;

    const EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context = emscripten_webgl_get_current_context();
    if (context <= 0) {
        return true;
    }

    EmscriptenWebGLContextAttributes attributes;
    emscripten_webgl_init_context_attributes(&attributes);
    if (emscripten_webgl_get_context_attributes(context, &attributes) != EMSCRIPTEN_RESULT_SUCCESS) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "BgfxRenderer::Query_Native_Window failed to query the current Emscripten WebGL context for %s",
            canvas_id);
        return false;
    }

    if (attributes.majorVersion < 2) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "BgfxRenderer::Query_Native_Window requires a WebGL 2 context for %s but the current context is WebGL %d",
            canvas_id,
            attributes.majorVersion);
        return false;
    }

    platform_data.context = reinterpret_cast<void *>(static_cast<uintptr_t>(context));
    return true;
#endif

    const SDL_PropertiesID native_window_properties = SDL_GetWindowProperties(window);
    if (native_window_properties == 0) {
        return false;
    }

    if (void *wayland_display = SDL_GetPointerProperty(native_window_properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr)) {
        void *wayland_surface = SDL_GetPointerProperty(native_window_properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
        if (wayland_surface == nullptr) {
            return false;
        }

        platform_data.ndt = wayland_display;
        platform_data.nwh = wayland_surface;
        platform_data.type = bgfx::NativeWindowHandleType::Wayland;
        return true;
    }

    if (void *x11_display = SDL_GetPointerProperty(native_window_properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr)) {
        const uintptr_t x11_window = static_cast<uintptr_t>(SDL_GetNumberProperty(native_window_properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
        if (x11_window == 0) {
            return false;
        }

        platform_data.ndt = x11_display;
        platform_data.nwh = reinterpret_cast<void *>(x11_window);
        platform_data.type = bgfx::NativeWindowHandleType::Default;
        return true;
    }

    if (void *win32_window = SDL_GetPointerProperty(native_window_properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) {
        platform_data.nwh = win32_window;
        return true;
    }

    if (void *cocoa_window = SDL_GetPointerProperty(native_window_properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr)) {
        platform_data.nwh = cocoa_window;
        return true;
    }

    return false;
}

bool Should_Use_Single_Threaded_Bgfx(SDL_Window *window)
{
    if (window == nullptr) {
        return false;
    }

    const SDL_PropertiesID window_properties = SDL_GetWindowProperties(window);
    if (window_properties == 0) {
        return false;
    }

    return SDL_GetPointerProperty(window_properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr) != nullptr;
}

uint8_t Expand_4_To_8(uint8_t value)
{
    return static_cast<uint8_t>((value << 4) | value);
}

uint8_t Expand_5_To_8(uint8_t value)
{
    return static_cast<uint8_t>((value << 3) | (value >> 2));
}

uint8_t Expand_6_To_8(uint8_t value)
{
    return static_cast<uint8_t>((value << 2) | (value >> 4));
}

uint32_t Convert_ARGB_To_ABGR(uint32_t argb_color)
{
    const uint32_t alpha = argb_color & 0xff000000u;
    const uint32_t red = (argb_color >> 16) & 0xffu;
    const uint32_t green = (argb_color >> 8) & 0xffu;
    const uint32_t blue = argb_color & 0xffu;
    return alpha | (blue << 16) | (green << 8) | red;
}

uint32_t Expand_RGB565_To_ARGB8888(uint16_t rgb)
{
    const uint32_t blue = static_cast<uint32_t>((rgb & 0x001fu) << 3);
    const uint32_t green = static_cast<uint32_t>((rgb & 0x07e0u) << 5);
    const uint32_t red = static_cast<uint32_t>((rgb & 0xf800u) << 8);
    return red | green | blue;
}

uint32_t Interpolate_RGB888(uint32_t color1, uint32_t color2, uint32_t weight1)
{
    const uint32_t weight2 = 255u - weight1;

    const uint32_t red_blue_mask = 0x00ff00ffu;
    const uint32_t green_mask = 0x0000ff00u;

    uint32_t red_blue_1 = (color1 & red_blue_mask) * weight1;
    uint32_t red_blue_2 = (color2 & red_blue_mask) * weight2;
    uint32_t green_1 = (color1 & green_mask) * weight1;
    uint32_t green_2 = (color2 & green_mask) * weight2;

    red_blue_1 = (red_blue_1 + red_blue_2) >> 8;
    green_1 = (green_1 + green_2) >> 8;
    return (red_blue_1 & red_blue_mask) | (green_1 & green_mask);
}

void Write_ARGB8888_To_BGRA8(std::vector<uint8_t> &destination, uint32_t width, uint32_t x, uint32_t y, uint32_t argb)
{
    const size_t pixel_index = (static_cast<size_t>(y) * width + x) * 4u;
    destination[pixel_index + 0] = static_cast<uint8_t>(argb & 0xffu);
    destination[pixel_index + 1] = static_cast<uint8_t>((argb >> 8) & 0xffu);
    destination[pixel_index + 2] = static_cast<uint8_t>((argb >> 16) & 0xffu);
    destination[pixel_index + 3] = static_cast<uint8_t>((argb >> 24) & 0xffu);
}

bool Convert_Compressed_Copy_To_BGRA8(
    WW3DFormat format,
    uint32_t width,
    uint32_t height,
    const uint8_t *source_pixels,
    std::vector<uint8_t> &converted_pixels)
{
    if (source_pixels == nullptr || width == 0 || height == 0) {
        return false;
    }

    const uint32_t block_width = (width + 3u) / 4u;
    const uint32_t block_height = (height + 3u) / 4u;
    const uint32_t block_size =
        format == WW3D_FORMAT_DXT1 ? 8u :
        format == WW3D_FORMAT_DXT3 || format == WW3D_FORMAT_DXT5 ? 16u : 0u;
    if (block_size == 0u) {
        return false;
    }

    converted_pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0u);

    for (uint32_t block_y = 0; block_y < block_height; ++block_y) {
        for (uint32_t block_x = 0; block_x < block_width; ++block_x) {
            const uint8_t *block = source_pixels + ((static_cast<size_t>(block_y) * block_width + block_x) * block_size);

            uint32_t alphas[16] = {};
            if (format == WW3D_FORMAT_DXT1) {
                std::fill(std::begin(alphas), std::end(alphas), 255u);
            } else if (format == WW3D_FORMAT_DXT3) {
                for (uint32_t row = 0; row < 4u; ++row) {
                    const uint16_t alpha_row = static_cast<uint16_t>(block[row * 2u]) |
                        (static_cast<uint16_t>(block[row * 2u + 1u]) << 8);
                    for (uint32_t column = 0; column < 4u; ++column) {
                        const uint32_t alpha4 = (alpha_row >> (column * 4u)) & 0x0fu;
                        alphas[row * 4u + column] = (alpha4 << 4) | alpha4;
                    }
                }
            } else if (format == WW3D_FORMAT_DXT5) {
                const uint8_t alpha0 = block[0];
                const uint8_t alpha1 = block[1];
                uint32_t alpha_palette[8] = {};
                alpha_palette[0] = alpha0;
                alpha_palette[1] = alpha1;
                if (alpha0 > alpha1) {
                    alpha_palette[2] = (6u * alpha0 + 1u * alpha1 + 3u) / 7u;
                    alpha_palette[3] = (5u * alpha0 + 2u * alpha1 + 3u) / 7u;
                    alpha_palette[4] = (4u * alpha0 + 3u * alpha1 + 3u) / 7u;
                    alpha_palette[5] = (3u * alpha0 + 4u * alpha1 + 3u) / 7u;
                    alpha_palette[6] = (2u * alpha0 + 5u * alpha1 + 3u) / 7u;
                    alpha_palette[7] = (1u * alpha0 + 6u * alpha1 + 3u) / 7u;
                } else {
                    alpha_palette[2] = (4u * alpha0 + 1u * alpha1 + 2u) / 5u;
                    alpha_palette[3] = (3u * alpha0 + 2u * alpha1 + 2u) / 5u;
                    alpha_palette[4] = (2u * alpha0 + 3u * alpha1 + 2u) / 5u;
                    alpha_palette[5] = (1u * alpha0 + 4u * alpha1 + 2u) / 5u;
                    alpha_palette[6] = 0u;
                    alpha_palette[7] = 255u;
                }

                uint64_t alpha_bits = 0u;
                for (uint32_t index = 0; index < 6u; ++index) {
                    alpha_bits |= static_cast<uint64_t>(block[2u + index]) << (index * 8u);
                }
                for (uint32_t index = 0; index < 16u; ++index) {
                    alphas[index] = alpha_palette[(alpha_bits >> (index * 3u)) & 0x7u];
                }
            }

            const uint8_t *color_block = block + (block_size - 8u);
            const uint16_t color0_565 = static_cast<uint16_t>(color_block[0]) |
                (static_cast<uint16_t>(color_block[1]) << 8);
            const uint16_t color1_565 = static_cast<uint16_t>(color_block[2]) |
                (static_cast<uint16_t>(color_block[3]) << 8);

            uint32_t colors[4] = {};
            colors[0] = Expand_RGB565_To_ARGB8888(color0_565);
            colors[1] = Expand_RGB565_To_ARGB8888(color1_565);

            const bool has_dxt1_transparency = format == WW3D_FORMAT_DXT1 && color0_565 <= color1_565;
            if (has_dxt1_transparency) {
                colors[2] = Interpolate_RGB888(colors[0], colors[1], 128u);
                colors[3] = 0u;
            } else {
                colors[2] = Interpolate_RGB888(colors[1], colors[0], 85u);
                colors[3] = Interpolate_RGB888(colors[0], colors[1], 85u);
            }

            for (uint32_t row = 0; row < 4u; ++row) {
                uint8_t color_indices = color_block[4u + row];
                for (uint32_t column = 0; column < 4u; ++column) {
                    const uint32_t pixel_x = block_x * 4u + column;
                    const uint32_t pixel_y = block_y * 4u + row;
                    if (pixel_x >= width || pixel_y >= height) {
                        color_indices >>= 2;
                        continue;
                    }

                    const uint32_t color_index = color_indices & 0x3u;
                    color_indices >>= 2;

                    uint32_t alpha = alphas[row * 4u + column];
                    if (format == WW3D_FORMAT_DXT1 && has_dxt1_transparency && color_index == 3u) {
                        alpha = 0u;
                    }

                    const uint32_t argb = (alpha << 24) | colors[color_index];
                    Write_ARGB8888_To_BGRA8(converted_pixels, width, pixel_x, pixel_y, argb);
                }
            }
        }
    }

    return true;
}

bool Convert_Surface_Copy_To_BGRA8(
    const SurfaceClass::SurfaceDescription &description,
    const uint8_t *source_pixels,
    std::vector<uint8_t> &converted_pixels)
{
    if (source_pixels == nullptr || description.Width == 0 || description.Height == 0) {
        return false;
    }

    const size_t pixel_count = static_cast<size_t>(description.Width) * static_cast<size_t>(description.Height);
    converted_pixels.resize(pixel_count * 4);

    for (size_t pixel_index = 0; pixel_index < pixel_count; ++pixel_index) {
        const uint8_t *source = source_pixels;
        uint8_t *destination = &converted_pixels[pixel_index * 4];

        switch (description.Format) {
        case WW3D_FORMAT_A8R8G8B8:
            destination[0] = source[0];
            destination[1] = source[1];
            destination[2] = source[2];
            destination[3] = source[3];
            source_pixels += 4;
            break;
        case WW3D_FORMAT_X8R8G8B8:
            destination[0] = source[0];
            destination[1] = source[1];
            destination[2] = source[2];
            destination[3] = 0xff;
            source_pixels += 4;
            break;
        case WW3D_FORMAT_R8G8B8:
            destination[0] = source[0];
            destination[1] = source[1];
            destination[2] = source[2];
            destination[3] = 0xff;
            source_pixels += 3;
            break;
        case WW3D_FORMAT_R5G6B5: {
            const uint16_t packed = static_cast<uint16_t>(source[0]) | (static_cast<uint16_t>(source[1]) << 8);
            destination[0] = Expand_5_To_8(static_cast<uint8_t>(packed & 0x1f));
            destination[1] = static_cast<uint8_t>(((packed >> 5) & 0x3f) * 255 / 63);
            destination[2] = Expand_5_To_8(static_cast<uint8_t>((packed >> 11) & 0x1f));
            destination[3] = 0xff;
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_X1R5G5B5:
        case WW3D_FORMAT_A1R5G5B5: {
            const uint16_t packed = static_cast<uint16_t>(source[0]) | (static_cast<uint16_t>(source[1]) << 8);
            destination[0] = Expand_5_To_8(static_cast<uint8_t>(packed & 0x1f));
            destination[1] = Expand_5_To_8(static_cast<uint8_t>((packed >> 5) & 0x1f));
            destination[2] = Expand_5_To_8(static_cast<uint8_t>((packed >> 10) & 0x1f));
            destination[3] = (description.Format == WW3D_FORMAT_A1R5G5B5 && (packed & 0x8000u) == 0) ? 0x00 : 0xff;
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_A4R4G4B4: {
            const uint16_t packed = static_cast<uint16_t>(source[0]) | (static_cast<uint16_t>(source[1]) << 8);
            destination[0] = Expand_4_To_8(static_cast<uint8_t>(packed & 0x000f));
            destination[1] = Expand_4_To_8(static_cast<uint8_t>((packed >> 4) & 0x000f));
            destination[2] = Expand_4_To_8(static_cast<uint8_t>((packed >> 8) & 0x000f));
            destination[3] = Expand_4_To_8(static_cast<uint8_t>((packed >> 12) & 0x000f));
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_X4R4G4B4: {
            const uint16_t packed = static_cast<uint16_t>(source[0]) | (static_cast<uint16_t>(source[1]) << 8);
            destination[0] = Expand_4_To_8(static_cast<uint8_t>(packed & 0x000f));
            destination[1] = Expand_4_To_8(static_cast<uint8_t>((packed >> 4) & 0x000f));
            destination[2] = Expand_4_To_8(static_cast<uint8_t>((packed >> 8) & 0x000f));
            destination[3] = 0xff;
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_A8: {
            destination[0] = 0xff;
            destination[1] = 0xff;
            destination[2] = 0xff;
            destination[3] = source[0];
            source_pixels += 1;
            break;
        }
        case WW3D_FORMAT_U8V8: {
            destination[0] = 0x00;
            destination[1] = source[1] ^ 0x80;
            destination[2] = source[0] ^ 0x80;
            destination[3] = 0xff;
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_L6V5U5: {
            const uint16_t packed = static_cast<uint16_t>(source[0]) | (static_cast<uint16_t>(source[1]) << 8);
            destination[0] = 0x00;
            destination[1] = Expand_5_To_8(static_cast<uint8_t>((packed >> 5) & 0x1f)) ^ 0x80;
            destination[2] = Expand_5_To_8(static_cast<uint8_t>(packed & 0x1f)) ^ 0x80;
            destination[3] = Expand_6_To_8(static_cast<uint8_t>((packed >> 10) & 0x3f));
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_X8L8V8U8: {
            destination[0] = source[3];
            destination[1] = source[1] ^ 0x80;
            destination[2] = source[0] ^ 0x80;
            destination[3] = source[2];
            source_pixels += 4;
            break;
        }
        case WW3D_FORMAT_L8: {
            destination[0] = source[0];
            destination[1] = source[0];
            destination[2] = source[0];
            destination[3] = 0xff;
            source_pixels += 1;
            break;
        }
        case WW3D_FORMAT_A8L8: {
            destination[0] = source[0];
            destination[1] = source[0];
            destination[2] = source[0];
            destination[3] = source[1];
            source_pixels += 2;
            break;
        }
        case WW3D_FORMAT_A4L4: {
            const uint8_t luminance = Expand_4_To_8(static_cast<uint8_t>(source[0] & 0x0f));
            destination[0] = luminance;
            destination[1] = luminance;
            destination[2] = luminance;
            destination[3] = Expand_4_To_8(static_cast<uint8_t>((source[0] >> 4) & 0x0f));
            source_pixels += 1;
            break;
        }
        case WW3D_FORMAT_R3G3B2: {
            const uint8_t packed = source[0];
            destination[0] = static_cast<uint8_t>((packed & 0x03) * 255 / 3);
            destination[1] = static_cast<uint8_t>(((packed >> 2) & 0x07) * 255 / 7);
            destination[2] = static_cast<uint8_t>(((packed >> 5) & 0x07) * 255 / 7);
            destination[3] = 0xff;
            source_pixels += 1;
            break;
        }
        case WW3D_FORMAT_A8R3G3B2: {
            const uint8_t packed_color = source[0];
            destination[0] = static_cast<uint8_t>((packed_color & 0x03) * 255 / 3);
            destination[1] = static_cast<uint8_t>(((packed_color >> 2) & 0x07) * 255 / 7);
            destination[2] = static_cast<uint8_t>(((packed_color >> 5) & 0x07) * 255 / 7);
            destination[3] = source[1];
            source_pixels += 2;
            break;
        }
        default:
            return false;
        }
    }

    return true;
}

bool Is_Compressed_Format(WW3DFormat format)
{
    switch (format) {
    case WW3D_FORMAT_DXT1:
    case WW3D_FORMAT_DXT2:
    case WW3D_FORMAT_DXT3:
    case WW3D_FORMAT_DXT4:
    case WW3D_FORMAT_DXT5:
        return true;
    default:
        return false;
    }
}

uint32_t Get_Compressed_Level_Size(WW3DFormat format, uint32_t width, uint32_t height)
{
    const uint32_t block_width = (width + 3u) / 4u;
    const uint32_t block_height = (height + 3u) / 4u;

    switch (format) {
    case WW3D_FORMAT_DXT1:
        return block_width * block_height * 8u;
    case WW3D_FORMAT_DXT2:
    case WW3D_FORMAT_DXT3:
    case WW3D_FORMAT_DXT4:
    case WW3D_FORMAT_DXT5:
        return block_width * block_height * 16u;
    default:
        return 0u;
    }
}

uint16_t Get_Next_Mip_Dimension(uint16_t dimension)
{
    return static_cast<uint16_t>(std::max<uint32_t>(dimension >> 1, 1u));
}

uint8_t Get_Full_Mip_Count(uint16_t width, uint16_t height)
{
    uint8_t mip_count = 1;
    while (width > 1u || height > 1u) {
        width = Get_Next_Mip_Dimension(width);
        height = Get_Next_Mip_Dimension(height);
        ++mip_count;
    }
    return mip_count;
}

std::vector<uint8_t> Downsample_BGRA8_Level(
    const std::vector<uint8_t> &source_pixels,
    uint16_t source_width,
    uint16_t source_height,
    uint16_t destination_width,
    uint16_t destination_height)
{
    std::vector<uint8_t> destination_pixels(
        static_cast<size_t>(destination_width) * static_cast<size_t>(destination_height) * 4u,
        0u);
    if (source_pixels.empty() || source_width == 0 || source_height == 0 || destination_width == 0 || destination_height == 0) {
        return destination_pixels;
    }

    for (uint16_t y = 0; y < destination_height; ++y) {
        const uint32_t source_y0 = (static_cast<uint32_t>(y) * source_height) / destination_height;
        uint32_t source_y1 = (static_cast<uint32_t>(y + 1u) * source_height) / destination_height;
        if (source_y1 <= source_y0) {
            source_y1 = std::min<uint32_t>(source_y0 + 1u, source_height);
        }

        for (uint16_t x = 0; x < destination_width; ++x) {
            const uint32_t source_x0 = (static_cast<uint32_t>(x) * source_width) / destination_width;
            uint32_t source_x1 = (static_cast<uint32_t>(x + 1u) * source_width) / destination_width;
            if (source_x1 <= source_x0) {
                source_x1 = std::min<uint32_t>(source_x0 + 1u, source_width);
            }

            uint32_t accum[4] = {};
            uint32_t sample_count = 0u;
            for (uint32_t source_y = source_y0; source_y < source_y1; ++source_y) {
                for (uint32_t source_x = source_x0; source_x < source_x1; ++source_x) {
                    const size_t source_offset =
                        (static_cast<size_t>(source_y) * static_cast<size_t>(source_width) + source_x) * 4u;
                    accum[0] += source_pixels[source_offset + 0u];
                    accum[1] += source_pixels[source_offset + 1u];
                    accum[2] += source_pixels[source_offset + 2u];
                    accum[3] += source_pixels[source_offset + 3u];
                    ++sample_count;
                }
            }

            if (sample_count == 0u) {
                continue;
            }

            const size_t destination_offset =
                (static_cast<size_t>(y) * static_cast<size_t>(destination_width) + x) * 4u;
            destination_pixels[destination_offset + 0u] = static_cast<uint8_t>(accum[0] / sample_count);
            destination_pixels[destination_offset + 1u] = static_cast<uint8_t>(accum[1] / sample_count);
            destination_pixels[destination_offset + 2u] = static_cast<uint8_t>(accum[2] / sample_count);
            destination_pixels[destination_offset + 3u] = static_cast<uint8_t>(accum[3] / sample_count);
        }
    }

    return destination_pixels;
}

void Initialize_Missing_Texture_Mips(
    bgfx::TextureHandle handle,
    WW3DFormat source_format,
    bgfx::TextureFormat::Enum bgfx_format,
    uint16_t base_width,
    uint16_t base_height,
    unsigned existing_mip_count,
    const std::vector<uint8_t> &last_uploaded_bgra8_level,
    uint16_t last_uploaded_width,
    uint16_t last_uploaded_height)
{
    if (!bgfx::isValid(handle) || existing_mip_count == 0u) {
        return;
    }

    const bool compressed = Is_Compressed_Format(source_format);
    const uint8_t full_mip_count = Get_Full_Mip_Count(base_width, base_height);
    if (existing_mip_count >= full_mip_count) {
        return;
    }

    const bool can_downsample_bgra8 = !compressed &&
        bgfx_format == bgfx::TextureFormat::BGRA8 &&
        !last_uploaded_bgra8_level.empty() &&
        last_uploaded_width != 0 &&
        last_uploaded_height != 0;

    std::vector<uint8_t> source_level_pixels = last_uploaded_bgra8_level;
    uint16_t source_level_width = last_uploaded_width;
    uint16_t source_level_height = last_uploaded_height;

    for (uint8_t level = static_cast<uint8_t>(existing_mip_count); level < full_mip_count; ++level) {
        const uint16_t mip_width = static_cast<uint16_t>(std::max<uint32_t>(base_width >> level, 1u));
        const uint16_t mip_height = static_cast<uint16_t>(std::max<uint32_t>(base_height >> level, 1u));

        std::vector<uint8_t> upload_pixels;
        if (can_downsample_bgra8) {
            upload_pixels = Downsample_BGRA8_Level(
                source_level_pixels,
                source_level_width,
                source_level_height,
                mip_width,
                mip_height);
            source_level_pixels = upload_pixels;
        } else {
            const uint32_t data_size = compressed
                ? Get_Compressed_Level_Size(source_format, mip_width, mip_height)
                : static_cast<uint32_t>(mip_width) * static_cast<uint32_t>(mip_height) * 4u;
            upload_pixels.assign(data_size, 0u);
        }

        const bgfx::Memory *memory = bgfx::copy(upload_pixels.data(), static_cast<uint32_t>(upload_pixels.size()));
        bgfx::updateTexture2D(handle, 0, level, 0, 0, mip_width, mip_height, memory);

        source_level_width = mip_width;
        source_level_height = mip_height;
    }
}

bool Get_Bgfx_Texture_Format(WW3DFormat format, bgfx::TextureFormat::Enum &bgfx_format, bool &direct_copy)
{
    direct_copy = true;

    switch (format) {
    case WW3D_FORMAT_UNKNOWN:
    case WW3D_FORMAT_A8R8G8B8:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        return true;
    case WW3D_FORMAT_X8R8G8B8:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    case WW3D_FORMAT_R5G6B5:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    case WW3D_FORMAT_A1R5G5B5:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    case WW3D_FORMAT_X1R5G5B5:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    case WW3D_FORMAT_A4R4G4B4:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    case WW3D_FORMAT_X4R4G4B4:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    case WW3D_FORMAT_DXT1:
        bgfx_format = bgfx::TextureFormat::BC1;
        return true;
    case WW3D_FORMAT_DXT2:
    case WW3D_FORMAT_DXT3:
        bgfx_format = bgfx::TextureFormat::BC2;
        return true;
    case WW3D_FORMAT_DXT4:
    case WW3D_FORMAT_DXT5:
        bgfx_format = bgfx::TextureFormat::BC3;
        return true;
    case WW3D_FORMAT_R8G8B8:
    case WW3D_FORMAT_R3G3B2:
    case WW3D_FORMAT_A8:
    case WW3D_FORMAT_A8R3G3B2:
    case WW3D_FORMAT_L8:
    case WW3D_FORMAT_A8L8:
    case WW3D_FORMAT_A4L4:
    case WW3D_FORMAT_U8V8:
    case WW3D_FORMAT_L6V5U5:
    case WW3D_FORMAT_X8L8V8U8:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        direct_copy = false;
        return true;
    default:
        bgfx_format = bgfx::TextureFormat::Count;
        direct_copy = false;
        return false;
    }
}

bool Get_Bgfx_Render_Target_Format(WW3DFormat format, bgfx::TextureFormat::Enum &bgfx_format)
{
    switch (format) {
    case WW3D_FORMAT_A8R8G8B8:
    case WW3D_FORMAT_X8R8G8B8:
        bgfx_format = bgfx::TextureFormat::BGRA8;
        return true;
    case WW3D_FORMAT_R5G6B5:
        bgfx_format = bgfx::TextureFormat::R5G6B5;
        return true;
    case WW3D_FORMAT_A1R5G5B5:
    case WW3D_FORMAT_X1R5G5B5:
        bgfx_format = bgfx::TextureFormat::BGR5A1;
        return true;
    case WW3D_FORMAT_A4R4G4B4:
    case WW3D_FORMAT_X4R4G4B4:
        bgfx_format = bgfx::TextureFormat::BGRA4;
        return true;
    default:
        bgfx_format = bgfx::TextureFormat::Count;
        return false;
    }
}

bool Is_Bgfx_Texture_Format_Supported(bgfx::TextureFormat::Enum bgfx_format, uint64_t texture_flags, uint32_t capability_flags)
{
    if (bgfx_format == bgfx::TextureFormat::Count) {
        return false;
    }

    const bgfx::Caps *caps = bgfx::getCaps();
    if (caps == nullptr) {
        return true;
    }

    return (caps->formats[bgfx_format] & capability_flags) != 0
        && bgfx::isTextureValid(0, false, 1, bgfx_format, texture_flags);
}

bool Get_Render_Target_Depth_Format(bgfx::TextureFormat::Enum &depth_format)
{
    static constexpr bgfx::TextureFormat::Enum kDepthFormats[] = {
        bgfx::TextureFormat::D24S8,
        bgfx::TextureFormat::D32,
        bgfx::TextureFormat::D24,
        bgfx::TextureFormat::D16,
        bgfx::TextureFormat::D32F,
        bgfx::TextureFormat::D24F,
        bgfx::TextureFormat::D16F};

    for (bgfx::TextureFormat::Enum candidate : kDepthFormats) {
        if (Is_Bgfx_Texture_Format_Supported(candidate, BGFX_TEXTURE_RT | BGFX_TEXTURE_RT_WRITE_ONLY, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER)) {
            depth_format = candidate;
            return true;
        }
    }

    depth_format = bgfx::TextureFormat::Count;
    return false;
}

const char *Get_Renderer_Name(bgfx::RendererType::Enum renderer_type)
{
    const RendererDescriptor *descriptor = Find_Renderer_Descriptor(renderer_type);
    return descriptor != nullptr ? descriptor->DisplayName : "auto";
}

bool Is_Runtime_Texture_Format_Supported(WW3DFormat format)
{
    bgfx::TextureFormat::Enum bgfx_format = bgfx::TextureFormat::Count;
    bool direct_copy = false;
    if (!Get_Bgfx_Texture_Format(format, bgfx_format, direct_copy)) {
        return false;
    }

    // Most legacy runtime texture formats are normalized into the preferred
    // 32-bit upload format before they reach bgfx, so they do not require
    // native support for the original packed source format.
    if (!direct_copy && !Is_Compressed_Format(format)) {
        return true;
    }

    return Is_Bgfx_Texture_Format_Supported(bgfx_format, BGFX_TEXTURE_NONE, BGFX_CAPS_FORMAT_TEXTURE_2D);
}

bool Is_Render_Target_Format_Supported(WW3DFormat format)
{
    bgfx::TextureFormat::Enum color_format = bgfx::TextureFormat::Count;
    if (!Get_Bgfx_Render_Target_Format(format, color_format)) {
        return false;
    }

    bgfx::TextureFormat::Enum depth_format = bgfx::TextureFormat::Count;
    return Get_Render_Target_Depth_Format(depth_format)
        && Is_Bgfx_Texture_Format_Supported(color_format, BGFX_TEXTURE_RT, BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER);
}

bgfx::RendererType::Enum Choose_Preferred_Renderer(void)
{
    const char *platform = SDL_GetPlatform();
    if (platform != nullptr && std::strcmp(platform, "Emscripten") == 0 && Is_Renderer_Supported(bgfx::RendererType::OpenGLES)) {
        return bgfx::RendererType::OpenGLES;
    }

    if (platform != nullptr && std::strcmp(platform, "Windows") == 0) {
        static constexpr bgfx::RendererType::Enum kWindowsOrder[] = {
            bgfx::RendererType::Direct3D11,
            bgfx::RendererType::Direct3D12,
            bgfx::RendererType::Vulkan,
            bgfx::RendererType::OpenGL};
        for (const bgfx::RendererType::Enum candidate : kWindowsOrder) {
            if (Is_Renderer_Supported(candidate)) {
                return candidate;
            }
        }
    }

    if (platform != nullptr && std::strcmp(platform, "Linux") == 0) {
        static constexpr bgfx::RendererType::Enum kLinuxOrder[] = {
            bgfx::RendererType::OpenGL,
            bgfx::RendererType::Vulkan,
            bgfx::RendererType::OpenGLES};
        for (const bgfx::RendererType::Enum candidate : kLinuxOrder) {
            if (Is_Renderer_Supported(candidate)) {
                return candidate;
            }
        }
    }

    return bgfx::RendererType::Count;
}
}

void BgfxRenderer::Reset_Requested_Renderer()
{
    RequestedRenderer = bgfx::RendererType::Count;
}

bool BgfxRenderer::Set_Requested_Renderer(const char *renderer_name)
{
    bgfx::RendererType::Enum renderer_type = bgfx::RendererType::Count;
    if (!Try_Parse_Renderer_Name(renderer_name, renderer_type)) {
        const std::string supported_renderers = Join_Supported_Renderer_Names();
        std::fprintf(stderr,
            "Unsupported renderer '%s'. Available renderer options: %s\n",
            renderer_name != nullptr ? renderer_name : "",
            supported_renderers.c_str());
        return false;
    }

    if (renderer_type != bgfx::RendererType::Count && !Is_Renderer_Sensible_For_Platform(renderer_type)) {
        const std::string supported_renderers = Join_Supported_Renderer_Names();
        std::fprintf(stderr,
            "Renderer '%s' is not available on %s. Available renderer options: %s\n",
            renderer_name != nullptr ? renderer_name : "",
            SDL_GetPlatform(),
            supported_renderers.c_str());
        return false;
    }

    if (renderer_type != bgfx::RendererType::Count && !Is_Renderer_Supported(renderer_type)) {
        const std::string supported_renderers = Join_Supported_Renderer_Names();
        std::fprintf(stderr,
            "Renderer '%s' is not compiled in for this build. Available renderer options: %s\n",
            renderer_name != nullptr ? renderer_name : "",
            supported_renderers.c_str());
        return false;
    }

    RequestedRenderer = renderer_type;
    return true;
}

bgfx::RendererType::Enum BgfxRenderer::Get_Requested_Renderer()
{
    return RequestedRenderer;
}

const char *BgfxRenderer::Get_Requested_Renderer_Name()
{
    const RendererDescriptor *descriptor = Find_Renderer_Descriptor(RequestedRenderer);
    return descriptor != nullptr ? descriptor->OptionName : "auto";
}

bool BgfxRenderer::Init(void *window_handle, bool lite)
{
    if (lite) {
        return true;
    }

    if (IsInitted) {
        return true;
    }

    if (!Update_Platform_Window(window_handle)) {
        WWDEBUG_SAY(("BgfxRenderer::Init failed to query native window data\n"));
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "BgfxRenderer::Init failed to query native window data");
        return false;
    }

    if (Should_Use_Single_Threaded_Bgfx(reinterpret_cast<SDL_Window *>(window_handle))) {
        WWDEBUG_SAY(("BgfxRenderer::Init using bgfx render thread on X11 to avoid slow single-threaded startup\n"));
    }

    bgfx::Init init;
    init.callback = &Callback;
    init.platformData = PlatformData;
    // ubuntu-touch: the back buffer has the window's size; Width/Height may be the logical size.
    init.resolution.width = Physical_Back_Buffer_Width(Width);
    init.resolution.height = Physical_Back_Buffer_Height(Height);
    init.resolution.reset = Get_Reset_Flags();

    bool initialized = false;
    const char *video_driver = SDL_GetCurrentVideoDriver();
    if (video_driver == nullptr) {
        video_driver = "unknown";
    }

    const bgfx::RendererType::Enum requested_renderer = RequestedRenderer;
    const bool explicit_renderer_request = requested_renderer != bgfx::RendererType::Count;
    const bgfx::RendererType::Enum preferred_renderer = explicit_renderer_request
        ? requested_renderer
        : Choose_Preferred_Renderer();
    if (preferred_renderer != bgfx::RendererType::Count) {
        WWDEBUG_SAY(("BgfxRenderer::Init %s %s on SDL platform '%s' video driver '%s'\n",
            explicit_renderer_request ? "requesting" : "preferring",
            Get_Renderer_Name(preferred_renderer),
            SDL_GetPlatform(),
            video_driver));
        init.type = preferred_renderer;
        initialized = bgfx::init(init);
        if (!initialized && !explicit_renderer_request) {
            WWDEBUG_SAY(("BgfxRenderer::Init preferred %s backend failed, falling back to auto selection\n",
                Get_Renderer_Name(preferred_renderer)));
        }
    }

    if (!initialized && !explicit_renderer_request) {
        init.type = bgfx::RendererType::Count;
        initialized = bgfx::init(init);
    }

    if (!initialized) {
        if (explicit_renderer_request) {
            WWDEBUG_SAY(("BgfxRenderer::Init requested %s backend failed\n", Get_Renderer_Name(requested_renderer)));
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "BgfxRenderer::Init requested %s backend failed",
                Get_Renderer_Name(requested_renderer));
        } else {
            WWDEBUG_SAY(("BgfxRenderer::Init bgfx::init failed\n"));
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "BgfxRenderer::Init bgfx::init failed");
        }
        return false;
    }

    WWDEBUG_SAY(("BgfxRenderer::Init initialized %s backend\n", Get_Renderer_Name(bgfx::getRendererType())));

    if (!Init_Render_Resources()) {
        WWDEBUG_SAY(("BgfxRenderer::Init failed to initialize renderer resources\n"));
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "BgfxRenderer::Init failed to initialize renderer resources");
        Shutdown_Render_Resources();
        bgfx::shutdown();
        return false;
    }

    Set_Current_Render_Target(nullptr);
    Ensure_Present_Target(Width, Height);
    ActiveWidth = Width;
    ActiveHeight = Height;
    Reset_Frame_State(ActiveWidth, ActiveHeight);
    Configure_Auto_Screenshot();

    IsInitted = true;
    return true;
}

bool BgfxRenderer::Configure_Window(void *window_handle, int width, int height, int, bool windowed, bool resize_window)
{
    SDL_Window *window = reinterpret_cast<SDL_Window *>(window_handle != nullptr ? window_handle : WindowHandle);
    if (window == nullptr) {
        return false;
    }

    bool sync_window = false;
    const bool fullscreen = Is_Window_Fullscreen(window);

    if (!windowed) {
        SDL_DisplayMode fullscreen_mode = {};
        const SDL_DisplayMode *requested_mode = nullptr;
        if (resize_window && width > 0 && height > 0) {
            const SDL_DisplayID display_id = SDL_GetDisplayForWindow(window);
            if (display_id != 0 &&
                SDL_GetClosestFullscreenDisplayMode(display_id, width, height, 0.0f, true, &fullscreen_mode)) {
                requested_mode = &fullscreen_mode;
            }
        }

        if (!SDL_SetWindowFullscreenMode(window, requested_mode)) {
            return false;
        }

        sync_window = true;
        if (!fullscreen && !SDL_SetWindowFullscreen(window, true)) {
            return false;
        }
    } else {
        if (fullscreen && !SDL_SetWindowFullscreen(window, false)) {
            return false;
        }

        sync_window = fullscreen;
        // ubuntu-touch: with a present transform the window's size is the shell's business (a phone
        // window fills the screen); the game's resolution follows it, not the other way round.
        if (resize_window && width > 0 && height > 0 && !Present_Transform_Active()) {
            if (!Resize_Window_For_Pixel_Size(window, static_cast<uint32_t>(width), static_cast<uint32_t>(height))) {
                return false;
            }
            sync_window = true;
        }
    }

    if (sync_window && !SDL_SyncWindow(window)) {
        return false;
    }

    return Update_Platform_Window(window);
}

void BgfxRenderer::Shutdown()
{
    if (!IsInitted) {
        return;
    }

    Clear_Overlay_Submission_Queue();
    Set_Current_Render_Target(nullptr);
    Destroy_Deferred_Texture_Handles();
    Destroy_Present_Resources();
    Shutdown_Render_Resources();
    bgfx::shutdown();
    Width = 0;
    Height = 0;
    ActiveWidth = 0;
    ActiveHeight = 0;
    BitDepth = 32;
    Windowed = true;
    WindowHandle = nullptr;
    PlatformData = {};
    IsInitted = false;
    AutoScreenshotEnabled = false;
    AutoScreenshotRequested = false;
    AutoScreenshotDelayMs = 0;
    AutoScreenshotStartTicks = 0;
    AutoScreenshotPath.clear();
    Reset_Frame_State(0, 0);
}

bool BgfxRenderer::Reset()
{
    if (!IsInitted) {
        return false;
    }

    Apply_Reset_State();
    return true;
}

void BgfxRenderer::Apply_Reset_State()
{
    Clear_Overlay_Submission_Queue();
    Set_Current_Render_Target(nullptr);
    Destroy_Deferred_Texture_Handles();
    bgfx::reset(Physical_Back_Buffer_Width(Width), Physical_Back_Buffer_Height(Height), Get_Reset_Flags());
    Ensure_Present_Target(Width, Height);
    ActiveWidth = Width;
    ActiveHeight = Height;
    Reset_Frame_State(ActiveWidth, ActiveHeight);
}

bool BgfxRenderer::Begin_Frame(bool clear_color, bool clear_depth, float red, float green, float blue)
{
    if (!IsInitted) {
        return false;
    }

    Clear_Overlay_Submission_Queue();
    Reset_Skinning_Frame();
    Apply_Clear(clear_color, clear_depth, red, green, blue);
    return true;
}

void BgfxRenderer::Clear_View(bool clear_color, bool clear_depth, const Vector3 &color)
{
    if (!IsInitted) {
        return;
    }

    Apply_Clear(clear_color, clear_depth, color.X, color.Y, color.Z);
}

void BgfxRenderer::Set_Viewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    if (!IsInitted) {
        return;
    }

    PendingViewportX = x;
    PendingViewportY = y;
    PendingViewportWidth = width;
    PendingViewportHeight = height;
}

bool BgfxRenderer::Set_Render_Target(TextureClass &texture)
{
    if (!IsInitted) {
        return false;
    }

    bgfx::FrameBufferHandle frame_buffer = texture.Get_Bgfx_Frame_Buffer();
    if (!bgfx::isValid(frame_buffer)) {
        return false;
    }

    Flush_Overlay_Submission_Queue();
    Clear_Overlay_Submission_Queue();
    ActiveWidth = static_cast<uint32_t>(texture.Get_Width());
    ActiveHeight = static_cast<uint32_t>(texture.Get_Height());
    Set_Current_Render_Target(&texture);
    Reset_Default_Viewport(ActiveWidth, ActiveHeight);
    Invalidate_Configured_Views();
    return true;
}

TextureClass *BgfxRenderer::Create_Render_Target_Texture(uint32_t width, uint32_t height, WW3DFormat format)
{
    if (!IsInitted || width == 0 || height == 0 || !Supports_Render_Target_Format(format)) {
        return nullptr;
    }

    const bgfx::Caps *caps = bgfx::getCaps();
    if (caps == nullptr || caps->limits.maxTextureSize == 0) {
        return nullptr;
    }

    uint32_t size = width;
    if (height < width) {
        size = height;
    }

    size = static_cast<uint32_t>(::Find_POT(static_cast<int>(size)));
    size = std::min(size, caps->limits.maxTextureSize);
    if (size == 0) {
        return nullptr;
    }

    TextureClass *texture = NEW_REF(
        TextureClass,
        (size, size, format, TextureClass::MIP_LEVELS_1, TextureClass::POOL_DEFAULT, true));
    if (texture == nullptr) {
        return nullptr;
    }

    if (!bgfx::isValid(texture->Get_Bgfx_Texture()) || !bgfx::isValid(texture->Get_Bgfx_Frame_Buffer())) {
        REF_PTR_RELEASE(texture);
        return nullptr;
    }

    return texture;
}

void BgfxRenderer::Reset_Render_Target()
{
    if (!IsInitted) {
        return;
    }

    Flush_Overlay_Submission_Queue();
    Clear_Overlay_Submission_Queue();
    ActiveWidth = Width;
    ActiveHeight = Height;
    Set_Current_Render_Target(nullptr);
    Reset_Default_Viewport(ActiveWidth, ActiveHeight);
    Invalidate_Configured_Views();
}

bool BgfxRenderer::Has_Render_Target()
{
    return IsInitted && CurrentRenderTargetTexture != nullptr && bgfx::isValid(Get_Current_Frame_Buffer());
}

void BgfxRenderer::Set_Camera(const Matrix3D &view, const Matrix4 &projection)
{
    if (!IsInitted) {
        return;
    }

    CurrentViewMatrix = Matrix4(view);
    CurrentProjectionMatrix = projection;
}

void BgfxRenderer::End_Frame()
{
    if (!IsInitted) {
        return;
    }

    Flush_Overlay_Submission_Queue();
    Maybe_Request_Auto_Screenshot();
    // ubuntu-touch: the present target into the window (rotated / scaled), or alpha 1 without one.
    Submit_Present_Pass(OverlayProgram, Texture0Uniform, OverlayConfigUniform, OverlayVertexLayout);
    Submit_Opaque_Alpha_Pass(OverlayProgram, Texture0Uniform, OverlayConfigUniform, OverlayVertexLayout, WhiteTexture,
        Physical_Back_Buffer_Width(Width), Physical_Back_Buffer_Height(Height));
    bgfx::frame();
    Advance_Geometry_Stream_Frame();
    Clear_Overlay_Submission_Queue();
    Destroy_Deferred_Texture_Handles();
    const bgfx::Stats *stats = bgfx::getStats();
    if (stats != nullptr) {
        const auto ticks_to_ms = [](int64_t ticks, int64_t frequency) -> double {
            if (ticks <= 0 || frequency <= 0) {
                return 0.0;
            }
            return static_cast<double>(ticks) * 1000.0 / static_cast<double>(frequency);
        };

        WWPerfMonClass::Record_Bgfx_Frame_Timing(
            ticks_to_ms(stats->cpuTimeFrame, stats->cpuTimerFreq),
            ticks_to_ms(stats->gpuTimeEnd - stats->gpuTimeBegin, stats->gpuTimerFreq),
            ticks_to_ms(stats->waitRender, stats->cpuTimerFreq),
            ticks_to_ms(stats->waitSubmit, stats->cpuTimerFreq),
            stats->numDraw);
    }
    Reset_Frame_View_Allocation();
}

void BgfxRenderer::Request_Screen_Shot(const char *file_path)
{
    if (!IsInitted) {
        return;
    }

    const char *resolved_path = (file_path != nullptr && *file_path != '\0') ? file_path : "ScreenShot.tga";
    // ubuntu-touch: the picture as the player sees it (the present target), not the rotated window.
    bgfx::requestScreenShot(Get_Present_Frame_Buffer(), resolved_path);
}

bool BgfxRenderer::Start_Movie_Capture(const char *file_path_base, float frame_rate)
{
    if (!IsInitted) {
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(MovieCaptureMutex);
        MovieCaptureActive = true;
        MovieCaptureConfigured = false;
        MovieCaptureFormat = bgfx::TextureFormat::Count;
        MovieCaptureFrameRate = frame_rate;
        MovieCaptureBasePath = (file_path_base != nullptr && *file_path_base != '\0') ? file_path_base : "Movie";
        MovieCaptureFrameIndex = 0;
        MovieCaptureSequence = 0;
        MovieCaptureConsumedSequence = 0;
        LatestMovieFrame = {};
    }

    Apply_Reset_State();
    return true;
}

void BgfxRenderer::Stop_Movie_Capture()
{
    if (!IsInitted) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock(MovieCaptureMutex);
        if (!MovieCaptureActive) {
            return;
        }
        MovieCaptureActive = false;
        MovieCaptureConfigured = false;
        MovieCaptureFormat = bgfx::TextureFormat::Count;
        MovieCaptureFrameRate = 0.0f;
        MovieCaptureBasePath.clear();
        MovieCaptureFrameIndex = 0;
        MovieCaptureSequence = 0;
        MovieCaptureConsumedSequence = 0;
        LatestMovieFrame = {};
    }

    Apply_Reset_State();
}

bool BgfxRenderer::Write_Latest_Movie_Frame()
{
    CapturedMovieFrame frame;
    std::string base_path;
    uint32_t frame_index = 0;

    {
        std::lock_guard<std::mutex> lock(MovieCaptureMutex);
        if (!MovieCaptureActive || LatestMovieFrame.Sequence == 0 || LatestMovieFrame.Sequence == MovieCaptureConsumedSequence) {
            return false;
        }

        frame = LatestMovieFrame;
        MovieCaptureConsumedSequence = LatestMovieFrame.Sequence;
        base_path = MovieCaptureBasePath;
        frame_index = MovieCaptureFrameIndex++;
    }

    const std::string file_path = Build_Movie_Frame_Path(base_path, frame_index);
    const bool saved = Write_BGRA_TGA(file_path.c_str(), frame.Width, frame.Height, frame.Pitch, frame.Pixels.data(), frame.YFlip);
    if (!saved) {
        WWDEBUG_SAY(("bgfx movie capture failed to write %s\n", file_path.c_str()));
    }
    return saved;
}

bool BgfxRenderer::Is_Movie_Capture_Active()
{
    std::lock_guard<std::mutex> lock(MovieCaptureMutex);
    return MovieCaptureActive;
}

float BgfxRenderer::Get_Movie_Capture_Frame_Rate()
{
    std::lock_guard<std::mutex> lock(MovieCaptureMutex);
    return MovieCaptureFrameRate;
}

void BgfxRenderer::Get_Render_Target_Resolution(int &width, int &height, int &bits, bool &windowed)
{
    width = static_cast<int>(ActiveWidth);
    height = static_cast<int>(ActiveHeight);
    bits = static_cast<int>(BitDepth);
    windowed = Windowed;
}

void BgfxRenderer::Get_Device_Resolution(int &width, int &height, int &bits, bool &windowed)
{
    width = static_cast<int>(Width);
    height = static_cast<int>(Height);
    bits = static_cast<int>(BitDepth);
    windowed = Windowed;
}

const bgfx::VertexLayout &BgfxRenderer::Get_Fixed_Function_Layout()
{
    return FixedFunctionLayout;
}

uint16_t BgfxRenderer::Get_Main_View_Id()
{
    return CurrentMainViewId;
}

uint16_t BgfxRenderer::Get_View_Id(const Matrix4 &view, const Matrix4 &projection, bool preserve_order)
{
    if (!IsInitted) {
        return CurrentMainViewId;
    }

    return Configure_View(
        view,
        projection,
        preserve_order ? bgfx::ViewMode::Sequential : bgfx::ViewMode::Default);
}

const Matrix4 &BgfxRenderer::Get_Current_View_Matrix()
{
    return CurrentViewMatrix;
}

const Matrix4 &BgfxRenderer::Get_Current_Projection_Matrix()
{
    return CurrentProjectionMatrix;
}

bgfx::TextureHandle BgfxRenderer::Get_White_Texture()
{
    return WhiteTexture;
}

bgfx::UniformHandle BgfxRenderer::Get_Texture0_Uniform()
{
    return Texture0Uniform;
}

bgfx::UniformHandle BgfxRenderer::Get_Texture1_Uniform()
{
    return Texture1Uniform;
}

bgfx::ProgramHandle BgfxRenderer::Get_Overlay_Program()
{
    return OverlayProgram;
}

bgfx::ProgramHandle BgfxRenderer::Get_Movie_YUV_Program()
{
    return MovieYUVProgram;
}

bgfx::UniformHandle BgfxRenderer::Get_Movie_YUV_Config_Uniform()
{
    return MovieYUVConfigUniform;
}

bgfx::ProgramHandle BgfxRenderer::Get_Mesh_Program(MeshShaderProgram program, bool skinned, bool alpha_test, bool lite)
{
    static const bool discard_always = std::getenv("GGC_MESH_DISCARD_ALWAYS") != nullptr;
    if (lite) {
        const bgfx::ProgramHandle light = MeshLitePrograms[program == MeshShaderProgram::MeshTexgen ? 1 : 0]
            [skinned ? 1 : 0][(alpha_test || discard_always) ? 1 : 0];
        if (bgfx::isValid(light)) {
            return light;
        }
    }
    if (!alpha_test && !discard_always) {
        const bgfx::ProgramHandle opaque = (program == MeshShaderProgram::MeshTexgen)
            ? (skinned ? MeshSkinTexgenOpaqueProgram : MeshTexgenOpaqueProgram)
            : (skinned ? MeshSkinOpaqueProgram : MeshOpaqueProgram);
        if (bgfx::isValid(opaque)) {
            return opaque;
        }
    }
    switch (program) {
    case MeshShaderProgram::Mesh:        return skinned ? MeshSkinProgram : MeshProgram;
    case MeshShaderProgram::MeshTexgen:  return skinned ? MeshSkinTexgenProgram : MeshTexgenProgram;
    default:                             return skinned ? MeshSkinProgram : MeshProgram;
    }
}

bgfx::UniformHandle BgfxRenderer::Get_Fog_Config_Uniform() { return MeshFogConfigUniform; }
bgfx::UniformHandle BgfxRenderer::Get_Fog_Color_Uniform() { return MeshFogColorUniform; }
bgfx::UniformHandle BgfxRenderer::Get_Frag_Config_Uniform() { return MeshFragConfigUniform; }
bgfx::UniformHandle BgfxRenderer::Get_Frag_Config2_Uniform() { return MeshFragConfig2Uniform; }

bool BgfxRenderer::Is_Skinned_Vertex_Format(unsigned fvf)
{
    return fvf == VERTEX_FORMAT_XYZNDUV2B1;
}

void BgfxRenderer::Reset_Skinning_Frame()
{
    SkinPaletteEntries.clear();
    NextSkinPaletteRow = 0;
    CurrentSkinPaletteValid = false;
}

bool BgfxRenderer::Bind_Skinning_Palette(const MeshClass &mesh)
{
    if (!bgfx::isValid(SkinPaletteTexture) ||
        !bgfx::isValid(MeshSkinPaletteUniform) ||
        !bgfx::isValid(MeshSkinPaletteInfoUniform)) {
        return false;
    }

    const SkinPaletteEntry * entry = nullptr;
    for (const SkinPaletteEntry & candidate : SkinPaletteEntries) {
        if (candidate.Mesh == &mesh) {
            entry = &candidate;
            break;
        }
    }

    if (entry == nullptr) {
        const HTreeClass * htree = mesh.Peek_Skin_HTree();
        if (htree == nullptr) {
            return false;
        }

        const int bone_count = htree->Num_Pivots();
        const uint16_t palette_width = static_cast<uint16_t>(bone_count * 3);
        if (bone_count <= 0 || palette_width > SkinPaletteWidth || NextSkinPaletteRow >= SkinPaletteHeight) {
            WWDEBUG_SAY(("BgfxRenderer::Bind_Skinning_Palette exceeded palette capacity for mesh %s (bones=%d)\n",
                mesh.Get_Name(), bone_count));
            return false;
        }

        std::vector<float> palette_data(static_cast<size_t>(palette_width) * 4u, 0.0f);
        for (int bone_index = 0; bone_index < bone_count; ++bone_index) {
            const Matrix3D & transform = htree->Get_Transform(bone_index);
            float * rows = palette_data.data() + static_cast<size_t>(bone_index) * 12u;
            rows[0] = transform[0][0];
            rows[1] = transform[0][1];
            rows[2] = transform[0][2];
            rows[3] = transform[0][3];
            rows[4] = transform[1][0];
            rows[5] = transform[1][1];
            rows[6] = transform[1][2];
            rows[7] = transform[1][3];
            rows[8] = transform[2][0];
            rows[9] = transform[2][1];
            rows[10] = transform[2][2];
            rows[11] = transform[2][3];
        }

        const bgfx::Memory * memory = bgfx::copy(
            palette_data.data(),
            static_cast<uint32_t>(palette_data.size() * sizeof(float)));
        bgfx::updateTexture2D(
            SkinPaletteTexture,
            0,
            0,
            0,
            NextSkinPaletteRow,
            palette_width,
            1,
            memory);

        SkinPaletteEntries.push_back({&mesh, NextSkinPaletteRow});
        entry = &SkinPaletteEntries.back();
        ++NextSkinPaletteRow;
    }

    CurrentSkinPaletteInfo[0] = static_cast<float>(entry->Row);
    CurrentSkinPaletteInfo[1] = 1.0f / static_cast<float>(SkinPaletteWidth);
    CurrentSkinPaletteInfo[2] = 1.0f / static_cast<float>(SkinPaletteHeight);
    CurrentSkinPaletteInfo[3] = 0.0f;
    CurrentSkinPaletteValid = true;
    return true;
}

bool BgfxRenderer::Apply_Current_Skinning_Binding()
{
    if (!CurrentSkinPaletteValid ||
        !bgfx::isValid(SkinPaletteTexture) ||
        !bgfx::isValid(MeshSkinPaletteUniform) ||
        !bgfx::isValid(MeshSkinPaletteInfoUniform)) {
        return false;
    }

    bgfx::setTexture(
        3,
        MeshSkinPaletteUniform,
        SkinPaletteTexture,
        BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP |
            BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
    bgfx::setUniform(MeshSkinPaletteInfoUniform, CurrentSkinPaletteInfo);
    return true;
}

const bgfx::VertexLayout &BgfxRenderer::Get_Overlay_Layout()
{
    return OverlayVertexLayout;
}

bool BgfxRenderer::Supports_Texture_Format(WW3DFormat format)
{
    return format != WW3D_FORMAT_UNKNOWN && Is_Runtime_Texture_Format_Supported(format);
}

bool BgfxRenderer::Supports_Render_Target_Format(WW3DFormat format)
{
    return format != WW3D_FORMAT_UNKNOWN && Is_Render_Target_Format_Supported(format);
}

bgfx::TextureHandle BgfxRenderer::Create_Texture_From_Surface(SurfaceClass &surface)
{
    int width = 0;
    int height = 0;
    int source_pixel_size = 0;
    uint8_t *source_pixels = surface.CreateCopy(&width, &height, &source_pixel_size, false);
    if (source_pixels == nullptr || width <= 0 || height <= 0) {
        delete[] source_pixels;
        return BGFX_INVALID_HANDLE;
    }

    SurfaceClass::SurfaceDescription description;
    surface.Get_Description(description);

    std::vector<uint8_t> converted_pixels;
    const bool converted = Convert_Surface_Copy_To_BGRA8(description, source_pixels, converted_pixels);
    delete[] source_pixels;

    if (!converted) {
        WWDEBUG_SAY(("BgfxRenderer::Create_Texture_From_Surface unsupported surface format %d\n", description.Format));
        return BGFX_INVALID_HANDLE;
    }

    const bgfx::Memory *texture_memory = bgfx::copy(converted_pixels.data(), static_cast<uint32_t>(converted_pixels.size()));
    return bgfx::createTexture2D(
        static_cast<uint16_t>(width),
        static_cast<uint16_t>(height),
        false,
        1,
        bgfx::TextureFormat::BGRA8,
        BGFX_TEXTURE_NONE,
        texture_memory);
}

bgfx::TextureHandle BgfxRenderer::Create_Texture(TextureClass &texture)
{
    bgfx::TextureFormat::Enum texture_format = bgfx::TextureFormat::BGRA8;
    bool direct_copy = false;
    if (texture.Is_Render_Target_Texture()) {
        if (!Get_Bgfx_Render_Target_Format(texture.Get_Texture_Format(), texture_format) ||
            !Supports_Render_Target_Format(texture.Get_Texture_Format())) {
            return BGFX_INVALID_HANDLE;
        }

        bgfx::TextureFormat::Enum depth_format = bgfx::TextureFormat::Count;
        if (!Get_Render_Target_Depth_Format(depth_format)) {
            WWDEBUG_SAY(("BgfxRenderer::Create_Texture could not find a depth format for render target textures\n"));
            return BGFX_INVALID_HANDLE;
        }

        bgfx::TextureHandle handle = bgfx::createTexture2D(
            static_cast<uint16_t>(texture.Get_Width()),
            static_cast<uint16_t>(texture.Get_Height()),
            false,
            1,
            texture_format,
            BGFX_TEXTURE_RT);
        if (!bgfx::isValid(handle)) {
            return BGFX_INVALID_HANDLE;
        }

        texture.BgfxDepthTexture = bgfx::createTexture2D(
            static_cast<uint16_t>(texture.Get_Width()),
            static_cast<uint16_t>(texture.Get_Height()),
            false,
            1,
            depth_format,
            BGFX_TEXTURE_RT | BGFX_TEXTURE_RT_WRITE_ONLY);
        if (!bgfx::isValid(texture.BgfxDepthTexture)) {
            bgfx::destroy(handle);
            return BGFX_INVALID_HANDLE;
        }

        bgfx::Attachment attachments[2];
        attachments[0].init(handle);
        attachments[1].init(texture.BgfxDepthTexture);
        if (!bgfx::isFrameBufferValid(2, attachments)) {
            bgfx::destroy(texture.BgfxDepthTexture);
            texture.BgfxDepthTexture = BGFX_INVALID_HANDLE;
            bgfx::destroy(handle);
            return BGFX_INVALID_HANDLE;
        }

        texture.BgfxFrameBuffer = bgfx::createFrameBuffer(2, attachments, false);
        if (!bgfx::isValid(texture.BgfxFrameBuffer)) {
            bgfx::destroy(texture.BgfxDepthTexture);
            texture.BgfxDepthTexture = BGFX_INVALID_HANDLE;
            bgfx::destroy(handle);
            return BGFX_INVALID_HANDLE;
        }
        return handle;
    }

    SurfaceClass *base_surface = texture.Get_Surface_Level(0);
    if (base_surface == nullptr) {
        return BGFX_INVALID_HANDLE;
    }

    SurfaceClass::SurfaceDescription base_description;
    base_surface->Get_Description(base_description);

    if (!Get_Bgfx_Texture_Format(base_description.Format, texture_format, direct_copy)) {
        base_surface->Release_Ref();
        return BGFX_INVALID_HANDLE;
    }

    const unsigned mip_level_count = texture.Get_Mip_Level_Count();
    const bool has_mips = mip_level_count > 1;
    const bool source_is_compressed = Is_Compressed_Format(base_description.Format);
    bgfx::TextureHandle handle = bgfx::createTexture2D(
        static_cast<uint16_t>(base_description.Width),
        static_cast<uint16_t>(base_description.Height),
        has_mips,
        1,
        texture_format,
        BGFX_TEXTURE_NONE);
    base_surface->Release_Ref();

    if (!bgfx::isValid(handle)) {
        return handle;
    }

    std::vector<uint8_t> last_uploaded_bgra8_level;
    uint16_t last_uploaded_width = 0u;
    uint16_t last_uploaded_height = 0u;
    const bool needs_mip_tail_init =
        has_mips &&
        mip_level_count < Get_Full_Mip_Count(
            static_cast<uint16_t>(base_description.Width),
            static_cast<uint16_t>(base_description.Height));

    for (unsigned level = 0; level < mip_level_count; ++level) {
        SurfaceClass *surface = texture.Get_Surface_Level(level);
        if (surface == nullptr) {
            bgfx::destroy(handle);
            return BGFX_INVALID_HANDLE;
        }

        SurfaceClass::SurfaceDescription description;
        surface->Get_Description(description);

        int width = 0;
        int height = 0;
        int source_pixel_size = 0;
        uint8_t *source_pixels = surface->CreateCopy(&width, &height, &source_pixel_size, false);
        surface->Release_Ref();

        if (source_pixels == nullptr || width <= 0 || height <= 0) {
            delete[] source_pixels;
            bgfx::destroy(handle);
            return BGFX_INVALID_HANDLE;
        }

        const bgfx::Memory *memory = nullptr;
        std::vector<uint8_t> converted_pixels;
        if (direct_copy) {
            const uint32_t data_size = Is_Compressed_Format(description.Format)
                ? Get_Compressed_Level_Size(description.Format, static_cast<uint32_t>(width), static_cast<uint32_t>(height))
                : static_cast<uint32_t>(width) * static_cast<uint32_t>(height) * static_cast<uint32_t>(source_pixel_size);
            memory = bgfx::copy(source_pixels, data_size);
            if (needs_mip_tail_init && texture_format == bgfx::TextureFormat::BGRA8 && !source_is_compressed) {
                last_uploaded_bgra8_level.assign(source_pixels, source_pixels + data_size);
                last_uploaded_width = static_cast<uint16_t>(width);
                last_uploaded_height = static_cast<uint16_t>(height);
            }
        } else {
            if (!Convert_Surface_Copy_To_BGRA8(description, source_pixels, converted_pixels)) {
                delete[] source_pixels;
                bgfx::destroy(handle);
                return BGFX_INVALID_HANDLE;
            }
            memory = bgfx::copy(converted_pixels.data(), static_cast<uint32_t>(converted_pixels.size()));
            if (needs_mip_tail_init && texture_format == bgfx::TextureFormat::BGRA8 && !source_is_compressed) {
                last_uploaded_bgra8_level = converted_pixels;
                last_uploaded_width = static_cast<uint16_t>(width);
                last_uploaded_height = static_cast<uint16_t>(height);
            }
        }

        delete[] source_pixels;
        bgfx::updateTexture2D(
            handle,
            0,
            static_cast<uint8_t>(level),
            0,
            0,
            static_cast<uint16_t>(width),
            static_cast<uint16_t>(height),
            memory);
    }

    if (needs_mip_tail_init) {
        Initialize_Missing_Texture_Mips(
            handle,
            base_description.Format,
            texture_format,
            static_cast<uint16_t>(base_description.Width),
            static_cast<uint16_t>(base_description.Height),
            mip_level_count,
            last_uploaded_bgra8_level,
            last_uploaded_width,
            last_uploaded_height);
    }

    return handle;
}

bgfx::ProgramHandle BgfxRenderer::Load_Program(const char *vertex_shader_name, const char *fragment_shader_name)
{
    bgfx::ShaderHandle vertex_shader = Load_Shader(vertex_shader_name);
    if (!bgfx::isValid(vertex_shader)) {
        return BGFX_INVALID_HANDLE;
    }

    bgfx::ShaderHandle fragment_shader = Load_Shader(fragment_shader_name);
    if (!bgfx::isValid(fragment_shader)) {
        bgfx::destroy(vertex_shader);
        return BGFX_INVALID_HANDLE;
    }

    return bgfx::createProgram(vertex_shader, fragment_shader, true);
}

void BgfxRenderer::Destroy_Program(bgfx::ProgramHandle &program)
{
    if (bgfx::isValid(program)) {
        bgfx::destroy(program);
        program = BGFX_INVALID_HANDLE;
    }
}

uint64_t BgfxRenderer::Build_Render_State(const ShaderClass &shader, unsigned cull_mode)
{
    uint64_t state = BGFX_STATE_MSAA;

    // In the active bgfx build, ShaderClass is still the authoritative owner of
    // color/depth/blend pipeline state. DX8Wrapper's cache does not yet populate
    // the broader D3DRS override surface consistently enough to drive bgfx state
	// directly without regressing core world/menu rendering.
	if (shader.Get_Color_Mask() == ShaderClass::COLOR_WRITE_ENABLE) {
		state |= BGFX_STATE_WRITE_RGB;
	}

    if (shader.Get_Depth_Mask() == ShaderClass::DEPTH_WRITE_ENABLE) {
        state |= BGFX_STATE_WRITE_Z;
    }

    state |= Convert_Depth_Test(shader.Get_Depth_Compare());

    const unsigned resolved_cull_mode = shader.Get_Cull_Mode() == ShaderClass::CULL_MODE_ENABLE ? cull_mode : D3DCULL_NONE;
    if (resolved_cull_mode == D3DCULL_CCW) {
        state |= BGFX_STATE_CULL_CCW;
    } else if (resolved_cull_mode == D3DCULL_CW) {
        state |= BGFX_STATE_CULL_CW;
    }

    if (shader.Get_Src_Blend_Func() != ShaderClass::SRCBLEND_ONE
        || shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO) {
        const uint64_t src_factor = Convert_Blend_Factor(shader.Get_Src_Blend_Func());
        const uint64_t dst_factor = Convert_Blend_Factor(shader.Get_Dst_Blend_Func());
        state |= BGFX_STATE_BLEND_FUNC(
            src_factor,
            dst_factor);
    }

    return state;
}

void BgfxRenderer::Apply_Render_State(const ShaderClass &shader, unsigned cull_mode, uint64_t extra_state)
{
    bgfx::setState(Build_Render_State(shader, cull_mode) | extra_state);
    bgfx::setStencil(Build_Stencil_State());
}

namespace
{
WW3D::OverlayStateDesc Build_Default_Overlay_State()
{
    return WW3D::OverlayStateDesc();
}

struct OverlayGeometryBinding
{
    bgfx::DynamicVertexBufferHandle VertexBuffer = BGFX_INVALID_HANDLE;
    bgfx::DynamicIndexBufferHandle IndexBuffer = BGFX_INVALID_HANDLE;
    uint32_t FirstVertex = 0;
    uint32_t FirstIndex = 0;

    void Bind(
        std::uint32_t vertex_offset,
        std::uint32_t vertex_count,
        std::uint32_t index_offset,
        std::uint32_t index_count) const
    {
        bgfx::setVertexBuffer(0, VertexBuffer, FirstVertex + vertex_offset, vertex_count);
        bgfx::setIndexBuffer(IndexBuffer, FirstIndex + index_offset, index_count);
    }
};

std::uint32_t Append_Overlay_Vertices(
    const WW3D::OverlaySubmitVertex *source_vertices,
    std::uint32_t vertex_count,
    std::vector<BgfxOverlayVertex> &converted_vertices)
{
    const std::uint32_t vertex_offset = static_cast<std::uint32_t>(converted_vertices.size());
    converted_vertices.resize(static_cast<size_t>(vertex_offset + vertex_count));
    for (std::uint32_t index = 0; index < vertex_count; ++index) {
        const WW3D::OverlaySubmitVertex &source = source_vertices[index];
        BgfxOverlayVertex &destination = converted_vertices[static_cast<size_t>(vertex_offset + index)];
        destination.X = source.X;
        destination.Y = source.Y;
        destination.Z = source.Z;
        destination.Diffuse = BgfxRenderer::Convert_Packed_Color(source.Diffuse);
        destination.U0 = source.U0;
        destination.V0 = source.V0;
    }
    return vertex_offset;
}

std::uint32_t Append_Overlay_Indices(
    const std::uint16_t *source_indices,
    std::uint32_t index_count,
    std::vector<std::uint16_t> &dest_indices)
{
    const std::uint32_t index_offset = static_cast<std::uint32_t>(dest_indices.size());
    dest_indices.insert(
        dest_indices.end(),
        source_indices,
        source_indices + index_count);
    return index_offset;
}

uint64_t Build_Overlay_Render_State(const WW3D::OverlayStateDesc &state)
{
    uint64_t render_state = BGFX_STATE_MSAA;

    if (state.ColorWrite) {
        render_state |= BGFX_STATE_WRITE_RGB;
    }

    if (state.DepthWrite) {
        render_state |= BGFX_STATE_WRITE_Z;
    }

    render_state |= Convert_Depth_Test(state.DepthCompare);

    if (state.SrcBlend != ShaderClass::SRCBLEND_ONE || state.DstBlend != ShaderClass::DSTBLEND_ZERO) {
        render_state |= BGFX_STATE_BLEND_FUNC(
            Convert_Blend_Factor(state.SrcBlend),
            Convert_Blend_Factor(state.DstBlend));
    }

    return render_state;
}

bool Prepare_Overlay_Geometry(
    const BgfxOverlayVertex *vertices,
    std::uint32_t vertex_count,
    const std::uint16_t *indices,
    std::uint32_t index_count,
    const bgfx::VertexLayout &layout,
    OverlayGeometryBinding &binding)
{
    if (vertices == nullptr || indices == nullptr || vertex_count == 0 || index_count == 0) {
        return false;
    }

    binding.VertexBuffer = Allocate_Stream_Vertices(layout, vertex_count, binding.FirstVertex);
    binding.IndexBuffer = Allocate_Stream_Indices(index_count, binding.FirstIndex);
    if (!bgfx::isValid(binding.VertexBuffer) || !bgfx::isValid(binding.IndexBuffer)) {
        return false;
    }
    bgfx::update(binding.VertexBuffer, binding.FirstVertex,
        bgfx::copy(vertices, vertex_count * sizeof(BgfxOverlayVertex)));
    bgfx::update(binding.IndexBuffer, binding.FirstIndex,
        bgfx::copy(indices, index_count * sizeof(std::uint16_t)));
    return true;
}

uint16_t Prepare_Overlay_View_For_Target(bgfx::FrameBufferHandle frame_buffer, std::uint32_t width, std::uint32_t height)
{
    const uint16_t view_id = Acquire_View(bgfx::ViewMode::Sequential, "Overlay");
    bgfx::setViewFrameBuffer(view_id, frame_buffer);
    bgfx::setViewRect(view_id, 0, 0, static_cast<uint16_t>(width), static_cast<uint16_t>(height));
    bgfx::setViewTransform(view_id, IdentityMatrix, IdentityMatrix);
    bgfx::setViewClear(view_id, 0, 0, 1.0f, 0);
    return view_id;
}

void Clear_Overlay_Submission_Queue()
{
    for (std::vector<QueuedOverlaySubmission>::iterator it = OverlaySubmissionQueue.begin();
         it != OverlaySubmissionQueue.end();
         ++it) {
        Release_Texture_Reference(it->Texture);
        Release_Texture_Reference(it->FrameBufferTexture);
    }
    OverlaySubmissionQueue.clear();
    OverlaySubmissionVertices.clear();
    OverlaySubmissionIndices.clear();
}

void Flush_Overlay_Submission_Queue()
{
    if (OverlaySubmissionQueue.empty()) {
        return;
    }

    const bgfx::ProgramHandle overlay_program = BgfxRenderer::Get_Overlay_Program();
    const bgfx::ProgramHandle movie_program = BgfxRenderer::Get_Movie_YUV_Program();
    const bgfx::UniformHandle movie_config_uniform = BgfxRenderer::Get_Movie_YUV_Config_Uniform();

    OverlayGeometryBinding binding;
    if (!Prepare_Overlay_Geometry(
            OverlaySubmissionVertices.data(),
            static_cast<std::uint32_t>(OverlaySubmissionVertices.size()),
            OverlaySubmissionIndices.data(),
            static_cast<std::uint32_t>(OverlaySubmissionIndices.size()),
            BgfxRenderer::Get_Overlay_Layout(),
            binding)) {
        return;
    }

    bool target_configured = false;
    uint16_t target_frame_buffer_index = InvalidFrameBufferIndex;
    std::uint32_t target_width = 0;
    std::uint32_t target_height = 0;
    uint16_t overlay_view_id = 0;

    for (std::vector<QueuedOverlaySubmission>::iterator it = OverlaySubmissionQueue.begin();
         it != OverlaySubmissionQueue.end();
         ++it) {
        QueuedOverlaySubmission &queued = *it;
        if (queued.VertexCount == 0 || queued.IndexCount == 0) {
            continue;
        }

        const bool is_yuv = queued.SubmissionType == QueuedOverlaySubmission::Type::YuvOverlay;
        if (is_yuv) {
            if (!bgfx::isValid(queued.LumaTexture)
                || !bgfx::isValid(queued.ChromaTexture)
                || !bgfx::isValid(movie_program)
                || !bgfx::isValid(movie_config_uniform)) {
                continue;
            }
        } else if (!bgfx::isValid(overlay_program)) {
            continue;
        }

        // ubuntu-touch: "the window" is the present target while a present transform is active.
        const bgfx::FrameBufferHandle frame_buffer = queued.FrameBufferTexture != nullptr
            ? Resolve_Frame_Buffer(queued.FrameBufferTexture)
            : Get_Present_Frame_Buffer();
        if (queued.FrameBufferTexture != nullptr && !bgfx::isValid(frame_buffer)) {
            continue;
        }

        const uint16_t frame_buffer_index = bgfx::isValid(frame_buffer)
            ? frame_buffer.idx
            : InvalidFrameBufferIndex;
        if (!target_configured ||
            target_frame_buffer_index != frame_buffer_index ||
            target_width != queued.TargetWidth ||
            target_height != queued.TargetHeight) {
            overlay_view_id = Prepare_Overlay_View_For_Target(
                frame_buffer,
                queued.TargetWidth,
                queued.TargetHeight);
            target_configured = true;
            target_frame_buffer_index = frame_buffer_index;
            target_width = queued.TargetWidth;
            target_height = queued.TargetHeight;
        }

        binding.Bind(
            queued.VertexOffset,
            queued.VertexCount,
            queued.IndexOffset,
            queued.IndexCount);
        if (is_yuv) {
            bgfx::setTexture(0, BgfxRenderer::Get_Texture0_Uniform(), queued.LumaTexture, queued.SamplerFlags);
            bgfx::setTexture(1, BgfxRenderer::Get_Texture1_Uniform(), queued.ChromaTexture, queued.SamplerFlags);

            const float movie_config[4] = {
                queued.FullRangeVideo ? 1.0f : 0.0f,
                0.0f,
                0.0f,
                0.0f
            };
            bgfx::setUniform(movie_config_uniform, movie_config);
            bgfx::setState(Build_Overlay_Render_State(Build_Default_Overlay_State()));
            bgfx::setStencil(Build_Stencil_State());
            bgfx::submit(overlay_view_id, movie_program);
        } else {
            bgfx::TextureHandle texture = BgfxRenderer::Get_White_Texture();
            std::uint32_t sampler_flags =
                BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT;
            if (queued.HasTexture && queued.Texture != NULL) {
                texture = queued.Texture->Get_Bgfx_Texture();
                sampler_flags = queued.Texture->Get_Bgfx_Sampler_Flags(0);
                if (!bgfx::isValid(texture)) {
                    texture = BgfxRenderer::Get_White_Texture();
                }
            }

            bgfx::setTexture(0, BgfxRenderer::Get_Texture0_Uniform(), texture, sampler_flags);
            BgfxRenderer::Apply_Overlay_Config(queued.HasTexture, queued.State.AlphaMaskTexture);
            bgfx::setState(Build_Overlay_Render_State(queued.State));
            bgfx::setStencil(Build_Stencil_State());
            bgfx::submit(overlay_view_id, overlay_program);
        }
    }

}
}

void BgfxRenderer::Apply_Overlay_Config(bool has_texture, bool alpha_mask_texture)
{
    float overlay_config[4] = {
        has_texture ? 1.0f : 0.0f,
        alpha_mask_texture ? 1.0f : 0.0f,
        0.0f,
        0.0f
    };
    bgfx::setUniform(OverlayConfigUniform, overlay_config);
}

bool BgfxRenderer::Submit_Overlay(const WW3D::OverlaySubmitDesc &submission)
{
    if (!IsInitted) {
        return false;
    }

    if (submission.Vertices == nullptr || submission.Indices == nullptr
        || submission.VertexCount == 0 || submission.IndexCount == 0
        || !bgfx::isValid(Get_Overlay_Program())) {
        return false;
    }

    QueuedOverlaySubmission queued;
    queued.SubmissionType = QueuedOverlaySubmission::Type::Overlay;
    queued.VertexOffset = Append_Overlay_Vertices(
        submission.Vertices,
        submission.VertexCount,
        OverlaySubmissionVertices);
    queued.VertexCount = submission.VertexCount;
    queued.IndexOffset = Append_Overlay_Indices(
        submission.Indices,
        submission.IndexCount,
        OverlaySubmissionIndices);
    queued.IndexCount = submission.IndexCount;
    queued.Texture = submission.Texture;
    if (queued.Texture != nullptr) {
        queued.Texture->Add_Ref();
    }
    queued.State = submission.State;
    queued.HasTexture = submission.HasTexture;
    Capture_Current_Render_Target(queued);
    queued.TargetWidth = ActiveWidth;
    queued.TargetHeight = ActiveHeight;
    OverlaySubmissionQueue.push_back(queued);
    return true;
}

bool BgfxRenderer::Submit_YUV_Overlay(const OverlayYUVSubmitDesc &submission)
{
    if (!IsInitted
        || !bgfx::isValid(submission.LumaTexture)
        || !bgfx::isValid(submission.ChromaTexture)
        || submission.Vertices == nullptr
        || submission.Indices == nullptr
        || submission.VertexCount == 0
        || submission.IndexCount == 0
        || !bgfx::isValid(Get_Movie_YUV_Program())
        || !bgfx::isValid(Get_Movie_YUV_Config_Uniform())) {
        return false;
    }

    QueuedOverlaySubmission queued;
    queued.SubmissionType = QueuedOverlaySubmission::Type::YuvOverlay;
    queued.VertexOffset = Append_Overlay_Vertices(
        submission.Vertices,
        submission.VertexCount,
        OverlaySubmissionVertices);
    queued.VertexCount = submission.VertexCount;
    queued.IndexOffset = Append_Overlay_Indices(
        submission.Indices,
        submission.IndexCount,
        OverlaySubmissionIndices);
    queued.IndexCount = submission.IndexCount;
    queued.LumaTexture = submission.LumaTexture;
    queued.ChromaTexture = submission.ChromaTexture;
    queued.SamplerFlags = submission.SamplerFlags;
    queued.FullRangeVideo = submission.FullRangeVideo;
    Capture_Current_Render_Target(queued);
    queued.TargetWidth = ActiveWidth;
    queued.TargetHeight = ActiveHeight;
    OverlaySubmissionQueue.push_back(queued);
    return true;
}

void BgfxRenderer::Destroy_Texture_Handle(bgfx::TextureHandle &handle)
{
    if (!bgfx::isValid(handle)) {
        return;
    }

    if (Is_Initted()) {
        DeferredTextureDestroys.push_back(handle);
    }

    handle = BGFX_INVALID_HANDLE;
}

namespace
{
StageColorOp Map_Stage0_Color_Op(const ShaderClass &shader)
{
    if (shader.Get_Texturing() == ShaderClass::TEXTURING_DISABLE) {
        return shader.Get_Primary_Gradient() == ShaderClass::GRADIENT_DISABLE
            ? STAGE_DISABLE : STAGE_SELECT_CURRENT;
    }
    switch (shader.Get_Primary_Gradient()) {
    case ShaderClass::GRADIENT_DISABLE:              return STAGE_SELECT_TEXTURE;
    case ShaderClass::GRADIENT_ADD:                   return STAGE_ADD;
    case ShaderClass::GRADIENT_BUMPENVMAP:            return STAGE_BUMPENVMAP;
    case ShaderClass::GRADIENT_BUMPENVMAPLUMINANCE:   return STAGE_BUMPENVMAP_LUM;
    case ShaderClass::GRADIENT_DOTPRODUCT3:           return STAGE_DOTPRODUCT3;
    default:                                          return STAGE_MODULATE;
    }
}

StageColorOp Map_Stage0_Alpha_Op(const ShaderClass &shader)
{
    if (shader.Get_Texturing() == ShaderClass::TEXTURING_DISABLE) {
        return shader.Get_Primary_Gradient() == ShaderClass::GRADIENT_DISABLE
            ? STAGE_DISABLE : STAGE_SELECT_CURRENT;
    }
    switch (shader.Get_Primary_Gradient()) {
    case ShaderClass::GRADIENT_DISABLE: return STAGE_SELECT_TEXTURE;
    case ShaderClass::GRADIENT_BUMPENVMAP:
    case ShaderClass::GRADIENT_BUMPENVMAPLUMINANCE:
    case ShaderClass::GRADIENT_DOTPRODUCT3:     return STAGE_DISABLE;
    default:                            return STAGE_MODULATE;
    }
}

StageColorOp Map_Stage1_Color_Op(const ShaderClass &shader)
{
    if (shader.Get_Texturing() == ShaderClass::TEXTURING_DISABLE) return STAGE_DISABLE;
    switch (shader.Get_Post_Detail_Color_Func()) {
    case ShaderClass::DETAILCOLOR_DETAIL:      return STAGE_SELECT_TEXTURE;
    case ShaderClass::DETAILCOLOR_SCALE:       return STAGE_MODULATE;
    case ShaderClass::DETAILCOLOR_INVSCALE:    return STAGE_ADDSMOOTH;
    case ShaderClass::DETAILCOLOR_ADD:         return STAGE_ADD;
    case ShaderClass::DETAILCOLOR_SUB:         return STAGE_SUBTRACT;
    case ShaderClass::DETAILCOLOR_BLEND:       return STAGE_BLEND_TEX_ALPHA;
    case ShaderClass::DETAILCOLOR_DETAILBLEND: return STAGE_BLEND_CUR_ALPHA;
    default:                                   return STAGE_DISABLE;
    }
}

StageColorOp Map_Stage1_Alpha_Op(const ShaderClass &shader)
{
    if (shader.Get_Texturing() == ShaderClass::TEXTURING_DISABLE) return STAGE_DISABLE;
    switch (shader.Get_Post_Detail_Alpha_Func()) {
    case ShaderClass::DETAILALPHA_DETAIL:   return STAGE_SELECT_TEXTURE;
    case ShaderClass::DETAILALPHA_SCALE:    return STAGE_MODULATE;
    case ShaderClass::DETAILALPHA_INVSCALE: return STAGE_ADDSMOOTH;
    default:                                return STAGE_DISABLE;
    }
}

float Resolve_Texgen_Mode(unsigned tci_flags)
{
    const unsigned mode = tci_flags & 0xffff0000u;
    if (mode == D3DTSS_TCI_CAMERASPACENORMAL) return 1.0f;
    if (mode == D3DTSS_TCI_CAMERASPACEPOSITION) return 2.0f;
    if (mode == D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR) return 3.0f;
    return 0.0f;
}

float Resolve_Tex_Transform_Flags(unsigned flags)
{
    if (flags == D3DTTFF_DISABLE) return 0.0f;
    if (flags == D3DTTFF_COUNT2) return 1.0f;
    return 2.0f; // D3DTTFF_COUNT3 | D3DTTFF_PROJECTED
}

unsigned Sanitize_Texcoord_Index(unsigned stage)
{
    const unsigned value = DX8Wrapper::Get_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX);
    return value != kUnsetRenderState ? value : (D3DTSS_TCI_PASSTHRU | stage);
}

unsigned Sanitize_Tex_Transform_Flags(unsigned stage)
{
    const unsigned value = DX8Wrapper::Get_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS);
    return value != kUnsetRenderState ? value : D3DTTFF_DISABLE;
}

}

MaterialClassification BgfxRenderer::Classify_Material(const ShaderClass &shader, const VertexMaterialClass *material, bool has_normals)
{
    MaterialClassification c{};

    // Determine program variant: Mesh or MeshTexgen
    // We need the texgen vertex shader whenever:
    //   - any stage has a TexMapper (texture coordinate generator), or
    //   - any stage sources its UVs from a non-identity UV array index.
    // In legacy D3D8 the fixed-function pipeline remapped stage N to UV set
    // `UVSource[N]` via D3DTSS_TEXCOORDINDEX. Meshes authored for multi-pass
    // lightmapping rely on this: different passes read different UV arrays
    // through the same texture stage. The non-texgen vertex shader hardwires
    // stage 0 -> a_texcoord0 and stage 1 -> a_texcoord1, so it would swap
    // base/lightmap UVs in those passes. Route anything that needs UV-source
    // remapping through the texgen shader, which already honours
    // D3DTSS_TEXCOORDINDEX via Apply_Texgen_Uniforms.
    bool needs_texgen = false;
    if (material != nullptr) {
        VertexMaterialClass *mutable_material = const_cast<VertexMaterialClass *>(material);
        for (int i = 0; i < 2; ++i) {
            if (mutable_material->Peek_Mapper(i) != nullptr) {
                needs_texgen = true;
                break;
            }
            const int expected_source = i;
            if (mutable_material->Get_UV_Source(i) != expected_source) {
                needs_texgen = true;
                break;
            }
        }
    }
    c.program = needs_texgen ? MeshShaderProgram::MeshTexgen : MeshShaderProgram::Mesh;

    // Pre-compute fragment config (stage ops from shader)
    c.frag_config[0] = static_cast<float>(Map_Stage0_Color_Op(shader));
    c.frag_config[1] = static_cast<float>(Map_Stage1_Color_Op(shader));

    float alpha_test_ref = -1.0f;
    float alpha_test_inverted = 0.0f;
    if (shader.Get_Alpha_Test() == ShaderClass::ALPHATEST_ENABLE) {
        unsigned char alphareference = 0x60;
        if (shader.Get_Src_Blend_Func() == ShaderClass::SRCBLEND_ONE_MINUS_SRC_ALPHA) {
            alphareference = 0xff - 0x60;
            alpha_test_inverted = 1.0f;
        }
        alpha_test_ref = static_cast<float>(alphareference) / 255.0f;
    }
    c.frag_config[2] = alpha_test_ref;
    c.frag_config[3] = static_cast<float>(Map_Stage0_Alpha_Op(shader));

    float fog_mode = 0.0f;
    switch (shader.Get_Fog_Func()) {
    case ShaderClass::FOG_ENABLE:         fog_mode = 1.0f; break;
    case ShaderClass::FOG_SCALE_FRAGMENT: fog_mode = 2.0f; break;
    case ShaderClass::FOG_WHITE:          fog_mode = 3.0f; break;
    default: break;
    }

    c.frag_config2[0] = static_cast<float>(Map_Stage1_Alpha_Op(shader));
    c.frag_config2[1] = fog_mode;
    c.frag_config2[2] = alpha_test_inverted;
    c.frag_config2[3] = 0.0f;

    // Pre-compute lighting config and material colors
    bool uses_lighting = material != nullptr && material->Get_Lighting();

    if (uses_lighting) {
        // Lighting mode: 1 = emissive only (no normals), 2 = full per-pixel lighting
        c.lit_config[0] = has_normals ? 2.0f : 1.0f;

        // Color sources from material (COLOR1 = vertex color, MATERIAL = material color)
        auto resolve_source = [](unsigned src) -> float {
            return (src == VertexMaterialClass::COLOR1) ? 1.0f : 0.0f;
        };
        c.lit_config[1] = resolve_source(material->Get_Diffuse_Color_Source());
        c.lit_config[2] = resolve_source(material->Get_Ambient_Color_Source());
        c.lit_config[3] = resolve_source(material->Get_Emissive_Color_Source());

        // Material colors
        Vector3 ambient(1.0f, 1.0f, 1.0f);
        Vector3 diffuse(1.0f, 1.0f, 1.0f);
        Vector3 emissive(0.0f, 0.0f, 0.0f);
        material->Get_Ambient(&ambient);
        material->Get_Diffuse(&diffuse);
        material->Get_Emissive(&emissive);

        c.material_ambient[0] = ambient.X;
        c.material_ambient[1] = ambient.Y;
        c.material_ambient[2] = ambient.Z;
        c.material_ambient[3] = 1.0f;

        c.material_diffuse[0] = diffuse.X;
        c.material_diffuse[1] = diffuse.Y;
        c.material_diffuse[2] = diffuse.Z;
        c.material_diffuse[3] = material->Get_Opacity();

        c.material_emissive[0] = emissive.X;
        c.material_emissive[1] = emissive.Y;
        c.material_emissive[2] = emissive.Z;
        c.material_emissive[3] = 1.0f;
    } else {
        // Unlit: mode 0, material colors don't matter (vertex color is used directly)
        c.lit_config[0] = 0.0f;
        c.lit_config[1] = 0.0f;
        c.lit_config[2] = 0.0f;
        c.lit_config[3] = 0.0f;

        c.material_ambient[0] = 1.0f; c.material_ambient[1] = 1.0f;
        c.material_ambient[2] = 1.0f; c.material_ambient[3] = 1.0f;
        c.material_diffuse[0] = 1.0f; c.material_diffuse[1] = 1.0f;
        c.material_diffuse[2] = 1.0f; c.material_diffuse[3] = 1.0f;
        c.material_emissive[0] = 0.0f; c.material_emissive[1] = 0.0f;
        c.material_emissive[2] = 0.0f; c.material_emissive[3] = 1.0f;
    }

    return c;
}

void BgfxRenderer::Apply_Lighting_Uniforms(
    const MaterialClassification &classification,
    const WW3D::LightingSubmitDesc *lighting,
    const WW3D::FixedFunctionStateDesc *render_state)
{
    (void)render_state;
    bgfx::setUniform(MeshLitConfigUniform, classification.lit_config);
    const bool lighting_active = classification.lit_config[0] > 0.5f;
    if (lighting_active) {
        bgfx::setUniform(MeshMaterialAmbientUniform, classification.material_ambient);
        bgfx::setUniform(MeshMaterialDiffuseUniform, classification.material_diffuse);
        bgfx::setUniform(MeshMaterialEmissiveUniform, classification.material_emissive);

        float scene_ambient[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (lighting != nullptr) {
            scene_ambient[0] = lighting->SceneAmbient.X;
            scene_ambient[1] = lighting->SceneAmbient.Y;
            scene_ambient[2] = lighting->SceneAmbient.Z;
        } else {
            const unsigned ambient_color = DX8Wrapper::Get_DX8_Render_State(D3DRS_AMBIENT);
            if (ambient_color != kUnsetRenderState) {
                scene_ambient[0] = static_cast<float>((ambient_color >> 16) & 0xffu) / 255.0f;
                scene_ambient[1] = static_cast<float>((ambient_color >> 8) & 0xffu) / 255.0f;
                scene_ambient[2] = static_cast<float>(ambient_color & 0xffu) / 255.0f;
            }
        }
        float light_pos_type[MaxSubmitLights * 4u] = {};
        float light_dir_spot[MaxSubmitLights * 4u] = {};
        float light_diffuse_range[MaxSubmitLights * 4u] = {};
        float light_ambient_atten[MaxSubmitLights * 4u] = {};
        // ubuntu-touch: the fragment shader looks at this many light slots (scene_ambient.w) instead of
        // all 16 for every pixel; the lights are packed from slot 0 (the DX8 fallback below uses the
        // first four slots, with gaps for lights that are off)
        std::uint32_t light_slots = 4u;
        if (lighting != nullptr) {
            const std::uint32_t light_count = std::min<std::uint32_t>(lighting->LightCount, MaxSubmitLights);
            light_slots = light_count;
            for (std::uint32_t i = 0; i < light_count; ++i) {
                const WW3D::SubmitLightDesc &light = lighting->Lights[i];
                const size_t off = static_cast<size_t>(i) * 4u;

                light_pos_type[off + 0] = light.Position.X;
                light_pos_type[off + 1] = light.Position.Y;
                light_pos_type[off + 2] = light.Position.Z;
                light_pos_type[off + 3] = static_cast<float>(light.Type);

                light_dir_spot[off + 0] = light.Direction.X;
                light_dir_spot[off + 1] = light.Direction.Y;
                light_dir_spot[off + 2] = light.Direction.Z;
                light_dir_spot[off + 3] = light.SpotInnerCos;

                light_diffuse_range[off + 0] = light.Diffuse.X;
                light_diffuse_range[off + 1] = light.Diffuse.Y;
                light_diffuse_range[off + 2] = light.Diffuse.Z;
                light_diffuse_range[off + 3] = light.Range;

                light_ambient_atten[off + 0] = light.Ambient.X;
                light_ambient_atten[off + 1] = light.Ambient.Y;
                light_ambient_atten[off + 2] = light.Ambient.Z;
                light_ambient_atten[off + 3] = light.AttenuationStart;
            }
        } else {
            for (unsigned i = 0; i < 4u; ++i) {
                const D3DLIGHT8 &light = DX8Wrapper::Peek_Light(i);
                const size_t off = static_cast<size_t>(i) * 4u;
                if (!DX8Wrapper::Is_Light_Enabled(i)) {
                    continue;
                }

                float light_type = 0.0f;
                switch (light.Type) {
                case D3DLIGHT_DIRECTIONAL: light_type = 1.0f; break;
                case D3DLIGHT_POINT:       light_type = 2.0f; break;
                case D3DLIGHT_SPOT:        light_type = 3.0f; break;
                default: break;
                }
                if (light_type < 0.5f) {
                    continue;
                }

                const float attenuation_start =
                    light.Attenuation1 > 1.0e-6f ? (1.0f / light.Attenuation1) : light.Range;

                light_pos_type[off + 0] = light.Position.x;
                light_pos_type[off + 1] = light.Position.y;
                light_pos_type[off + 2] = light.Position.z;
                light_pos_type[off + 3] = light_type;

                light_dir_spot[off + 0] = light.Direction.x;
                light_dir_spot[off + 1] = light.Direction.y;
                light_dir_spot[off + 2] = light.Direction.z;
                light_dir_spot[off + 3] = light.Type == D3DLIGHT_SPOT ? std::cos(light.Theta) : -2.0f;

                light_diffuse_range[off + 0] = light.Diffuse.r;
                light_diffuse_range[off + 1] = light.Diffuse.g;
                light_diffuse_range[off + 2] = light.Diffuse.b;
                light_diffuse_range[off + 3] = light.Range;

                light_ambient_atten[off + 0] = light.Ambient.r;
                light_ambient_atten[off + 1] = light.Ambient.g;
                light_ambient_atten[off + 2] = light.Ambient.b;
                light_ambient_atten[off + 3] = attenuation_start;
            }
        }
        scene_ambient[3] = static_cast<float>(light_slots);
        bgfx::setUniform(MeshSceneAmbientUniform, scene_ambient);
        bgfx::setUniform(MeshLightPosTypeUniform, light_pos_type, MaxSubmitLights);
        bgfx::setUniform(MeshLightDirSpotUniform, light_dir_spot, MaxSubmitLights);
        bgfx::setUniform(MeshLightDiffuseRangeUniform, light_diffuse_range, MaxSubmitLights);
        bgfx::setUniform(MeshLightAmbientAttenUniform, light_ambient_atten, MaxSubmitLights);
    }
}

void BgfxRenderer::Apply_Bump_Env_Matrix(const WW3D::FixedFunctionStateDesc *render_state)
{
    float bump_mat[4];
    if (render_state != nullptr) {
        std::memcpy(bump_mat, render_state->BumpEnvMatrix, sizeof(bump_mat));
    } else {
        auto dw2f = [](unsigned dw) -> float {
            float f;
            std::memcpy(&f, &dw, sizeof(f));
            return f;
        };
        bump_mat[0] = dw2f(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT00));
        bump_mat[1] = dw2f(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT01));
        bump_mat[2] = dw2f(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT10));
        bump_mat[3] = dw2f(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT11));
    }
    bgfx::setUniform(MeshBumpEnvMatUniform, bump_mat);
}

void BgfxRenderer::Apply_Bump_Env_Uniforms(
    const MaterialClassification &classification,
    const WW3D::FixedFunctionStateDesc *render_state)
{
    const float stage0_op = classification.frag_config[0];
    if (stage0_op <= 8.5f || stage0_op >= 10.5f) return;

    Apply_Bump_Env_Matrix(render_state);

    float bump_lum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (render_state != nullptr) {
        bump_lum[0] = render_state->BumpEnvLuminanceScale;
        bump_lum[1] = render_state->BumpEnvLuminanceOffset;
    } else {
        auto dw2f = [](unsigned dw) -> float {
            float f;
            std::memcpy(&f, &dw, sizeof(f));
            return f;
        };
        bump_lum[0] = dw2f(DX8Wrapper::Get_Texture_Stage_State(1, D3DTSS_BUMPENVLSCALE));
        bump_lum[1] = dw2f(DX8Wrapper::Get_Texture_Stage_State(1, D3DTSS_BUMPENVLOFFSET));
    }
    bgfx::setUniform(MeshBumpEnvLumUniform, bump_lum);
}

void BgfxRenderer::Apply_Texgen_Uniforms(const WW3D::FixedFunctionStateDesc *render_state)
{
    const unsigned tci0 = render_state != nullptr
        ? render_state->TexcoordIndex[0]
        : Sanitize_Texcoord_Index(0);
    const unsigned tci1 = render_state != nullptr
        ? render_state->TexcoordIndex[1]
        : Sanitize_Texcoord_Index(1);
    float texgen_mode[4] = {
        Resolve_Texgen_Mode(tci0),
        static_cast<float>(tci0 & 0xffffu),
        Resolve_Texgen_Mode(tci1),
        static_cast<float>(tci1 & 0xffffu)};
    bgfx::setUniform(MeshTexgenModeUniform, texgen_mode);

    const unsigned ttf0 = render_state != nullptr
        ? render_state->TextureTransformFlags[0]
        : Sanitize_Tex_Transform_Flags(0);
    const unsigned ttf1 = render_state != nullptr
        ? render_state->TextureTransformFlags[1]
        : Sanitize_Tex_Transform_Flags(1);
    float tex_transform_flags[4] = {
        Resolve_Tex_Transform_Flags(ttf0),
        Resolve_Tex_Transform_Flags(ttf1),
        0.0f, 0.0f};
    bgfx::setUniform(MeshTexTransformFlagsUniform, tex_transform_flags);

    Matrix4 tex_transform0(true);
    Matrix4 tex_transform1(true);
    if (render_state != nullptr) {
        tex_transform0 = render_state->TextureTransforms[0];
        tex_transform1 = render_state->TextureTransforms[1];
    } else {
        if (ttf0 != D3DTTFF_DISABLE) DX8Wrapper::Get_Transform(D3DTS_TEXTURE0, tex_transform0);
        if (ttf1 != D3DTTFF_DISABLE) DX8Wrapper::Get_Transform(D3DTS_TEXTURE1, tex_transform1);
    }

    const Matrix4 bgfx_tex_transform0 = tex_transform0.Transpose();
    const Matrix4 bgfx_tex_transform1 = tex_transform1.Transpose();

    float tex_mat0[16];
    float tex_mat1[16];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            tex_mat0[r * 4 + c] = bgfx_tex_transform0[r][c];
            tex_mat1[r * 4 + c] = bgfx_tex_transform1[r][c];
        }
    }
    bgfx::setUniform(MeshTexTransform0Uniform, tex_mat0);
    bgfx::setUniform(MeshTexTransform1Uniform, tex_mat1);
}

void BgfxRenderer::Apply_Cutout_Shadow_Material(
    const MaterialClassification &classification,
    const WW3D::FixedFunctionStateDesc *render_state,
    const Matrix4 &main_model_view)
{
    bgfx::setUniform(MeshFragConfigUniform, classification.frag_config);
    bgfx::setUniform(MeshFragConfig2Uniform, classification.frag_config2);
    bgfx::setUniform(MeshLitConfigUniform, classification.lit_config);
    bgfx::setUniform(MeshMaterialDiffuseUniform, classification.material_diffuse);
    bgfx::setUniform(ShadowMaterialModelViewUniform, &main_model_view[0][0]);

    if (classification.program == MeshShaderProgram::MeshTexgen) {
        Apply_Texgen_Uniforms(render_state);
    } else {
        // The plain main shader ignores mapper state and routes UV0/UV1 directly.
        const WW3D::FixedFunctionStateDesc passthrough_state;
        Apply_Texgen_Uniforms(&passthrough_state);
    }

    const float stage0_op = classification.frag_config[0];
    if (stage0_op > 8.5f && stage0_op < 10.5f && classification.frag_config2[0] > 0.5f) {
        Apply_Bump_Env_Matrix(render_state);
    }
}

std::uint32_t BgfxRenderer::Convert_Packed_Color(std::uint32_t argb_color)
{
    return Convert_ARGB_To_ABGR(argb_color);
}

// ============================================================================
// Draw submission (merged from bgfxfixedfunction.cpp)
// ============================================================================

namespace
{
// ubuntu-touch: GGC_TEXTURE_DEBUG=1 logs the draws that met a texture still loading (the first 400)
void Note_Texture_Still_Loading(const TextureClass *texture, const char *what)
{
    static const bool enabled = std::getenv("GGC_TEXTURE_DEBUG") != nullptr;
    static unsigned lines = 0;
    if (!enabled || lines >= 400) {
        return;
    }
    ++lines;
    std::fprintf(stderr, "[tex] frame %u: '%s' still loading: %s\n", WW3D::Get_Frame_Count(),
        texture->Get_Texture_Name().Peek_Buffer(), what);
}

bgfx::TextureHandle Resolve_Texture_Handle(TextureClass *texture)
{
    if (texture == nullptr) {
        return bgfx::isValid(BlackTexture) ? BlackTexture : BgfxRenderer::Get_White_Texture();
    }

    if (!texture->Is_Initialized()) {
        TextureLoader::Request_Background_Loading(texture);
        Note_Texture_Still_Loading(texture, "drawn white");
        return BgfxRenderer::Get_White_Texture();
    }

    bgfx::TextureHandle handle = texture->Get_Bgfx_Texture();
    if (bgfx::isValid(handle)) {
        return handle;
    }
    return BgfxRenderer::Get_White_Texture();
}

uint32_t Resolve_Sampler_Flags(TextureClass *texture, unsigned stage)
{
    return texture != nullptr ? texture->Get_Bgfx_Sampler_Flags(stage) : 0u;
}

enum class FillMode { Solid, Wireframe, Points };

FillMode Resolve_Fill_Mode(const WW3D::FixedFunctionStateDesc *render_state)
{
    const unsigned fill_mode = render_state != nullptr
        ? render_state->FillMode
        : DX8Wrapper::Get_DX8_Render_State(D3DRS_FILLMODE);
    switch (fill_mode) {
    case D3DFILL_POINT:     return FillMode::Points;
    case D3DFILL_WIREFRAME: return FillMode::Wireframe;
    default:                return FillMode::Solid;
    }
}

uint64_t Resolve_Primitive_State(FillMode fill_mode)
{
    switch (fill_mode) {
    case FillMode::Wireframe: return BGFX_STATE_PT_LINES;
    case FillMode::Points:    return BGFX_STATE_PT_POINTS | BGFX_STATE_POINT_SIZE(1);
    default:                  return 0u;
    }
}

uint32_t Resolve_Submitted_Index_Count(FillMode fill_mode, bool strip, unsigned short polygon_count)
{
    switch (fill_mode) {
    case FillMode::Wireframe:
        return static_cast<uint32_t>(polygon_count) * 6u;
    case FillMode::Points:
        return strip ? static_cast<uint32_t>(polygon_count) + 2u : static_cast<uint32_t>(polygon_count) * 3u;
    default:
        return static_cast<uint32_t>(polygon_count) * 3u;
    }
}

void Write_Wireframe_Triangle(uint16_t *destination, unsigned short a, unsigned short b, unsigned short c, unsigned short min_vertex_index)
{
    destination[0] = static_cast<uint16_t>(a - min_vertex_index);
    destination[1] = static_cast<uint16_t>(b - min_vertex_index);
    destination[2] = static_cast<uint16_t>(b - min_vertex_index);
    destination[3] = static_cast<uint16_t>(c - min_vertex_index);
    destination[4] = static_cast<uint16_t>(c - min_vertex_index);
    destination[5] = static_cast<uint16_t>(a - min_vertex_index);
}

// Convert source indices into submission indices, handling wireframe/points/strip
// expansion and min_vertex_index subtraction.
void Build_Submission_Indices(
    uint16_t *dest,
    const unsigned short *source,
    unsigned short polygon_count,
    uint32_t submitted_index_count,
    unsigned short min_vertex_index,
    FillMode fill_mode,
    bool strip)
{
    if (fill_mode == FillMode::Wireframe) {
        for (unsigned short tri = 0; tri < polygon_count; ++tri) {
            unsigned short a, b, c;
            if (strip) {
                const bool odd = (tri & 1u) != 0u;
                a = source[tri + (odd ? 1 : 0)];
                b = source[tri + (odd ? 0 : 1)];
                c = source[tri + 2];
            } else {
                a = source[tri * 3 + 0];
                b = source[tri * 3 + 1];
                c = source[tri * 3 + 2];
            }
            Write_Wireframe_Triangle(dest + tri * 6u, a, b, c, min_vertex_index);
        }
    } else if (strip && fill_mode == FillMode::Solid) {
        for (unsigned short tri = 0; tri < polygon_count; ++tri) {
            const bool odd = (tri & 1u) != 0u;
            dest[tri * 3 + 0] = static_cast<uint16_t>(source[tri + (odd ? 1 : 0)] - min_vertex_index);
            dest[tri * 3 + 1] = static_cast<uint16_t>(source[tri + (odd ? 0 : 1)] - min_vertex_index);
            dest[tri * 3 + 2] = static_cast<uint16_t>(source[tri + 2] - min_vertex_index);
        }
    } else {
        for (uint32_t i = 0; i < submitted_index_count; ++i) {
            dest[i] = static_cast<uint16_t>(source[i] - min_vertex_index);
        }
    }
}

void Build_Submission_Vertices(
    void *destination,
    const VertexBufferClass &vertex_buffer,
    unsigned vertex_buffer_offset,
    unsigned index_base_offset,
    unsigned short min_vertex_index,
    unsigned short vertex_count)
{
    const unsigned fvf = vertex_buffer.Vertex_Format_Info().Get_Vertex_Format();
    const unsigned fvf_size = vertex_buffer.Vertex_Format_Info().Get_Vertex_Size();
    const bool has_diffuse = (fvf & VERTEX_FORMAT_FLAG_DIFFUSE) != 0u;
    const bool has_specular = (fvf & VERTEX_FORMAT_FLAG_SPECULAR) != 0u;

    VertexBufferClass::AppendLockClass vertex_lock(
        const_cast<VertexBufferClass *>(&vertex_buffer),
        vertex_buffer_offset + index_base_offset + min_vertex_index,
        vertex_count);
    const unsigned char *source_vertices = reinterpret_cast<const unsigned char *>(vertex_lock.Get_Vertex_Array());

    unsigned char *destination_vertices = static_cast<unsigned char *>(destination);
    std::memcpy(destination_vertices, source_vertices, static_cast<size_t>(vertex_count) * fvf_size);

    if (has_diffuse) {
        const unsigned diffuse_offset = vertex_buffer.Vertex_Format_Info().Get_Diffuse_Offset();
        for (unsigned short v = 0; v < vertex_count; ++v) {
            uint32_t *color_ptr = reinterpret_cast<uint32_t *>(
                destination_vertices + static_cast<size_t>(v) * fvf_size + diffuse_offset);
            *color_ptr = BgfxRenderer::Convert_Packed_Color(*color_ptr);
        }
    }

    if (has_specular) {
        const unsigned specular_offset = vertex_buffer.Vertex_Format_Info().Get_Specular_Offset();
        for (unsigned short v = 0; v < vertex_count; ++v) {
            uint32_t *color_ptr = reinterpret_cast<uint32_t *>(
                destination_vertices + static_cast<size_t>(v) * fvf_size + specular_offset);
            *color_ptr = BgfxRenderer::Convert_Packed_Color(*color_ptr);
        }
    }
}

const bgfx::VertexLayout &Get_Vertex_Layout_For_Buffer(const VertexBufferClass &vertex_buffer)
{
    if (vertex_buffer.Type() == BUFFER_TYPE_RENDER ||
        vertex_buffer.Type() == BUFFER_TYPE_DYNAMIC_RENDER) {
        return static_cast<const RenderVertexBufferClass &>(vertex_buffer).Get_Bgfx_Vertex_Layout();
    }
    return BgfxRenderer::Get_Fixed_Function_Layout();
}

float Decode_Dword_As_Float(unsigned value)
{
    float decoded = 0.0f;
    std::memcpy(&decoded, &value, sizeof(decoded));
    return decoded;
}

void Apply_Fog_Uniforms(const WW3D::FixedFunctionStateDesc *render_state)
{
    bool fog_enabled = render_state != nullptr ? render_state->FogEnabled : DX8Wrapper::Get_Fog_Enable();
    bool range_fog = render_state != nullptr ? render_state->RangeFog : false;
    float fog_start = 0.0f;
    float fog_end = 0.0f;
    Vector3 fog_color_rgb(0.0f, 0.0f, 0.0f);
    if (render_state != nullptr) {
        fog_start = render_state->FogStart;
        fog_end = render_state->FogEnd;
        fog_color_rgb = render_state->FogColor;
    } else {
        if (fog_enabled) {
            unsigned fog_state = DX8Wrapper::Get_DX8_Render_State(D3DRS_FOGTABLEMODE);
            if (fog_state == D3DFOG_NONE) fog_state = DX8Wrapper::Get_DX8_Render_State(D3DRS_FOGVERTEXMODE);
            if (fog_state == D3DFOG_NONE || fog_state > D3DFOG_LINEAR) fog_enabled = false;
            range_fog = fog_enabled && DX8Wrapper::Get_DX8_Render_State(D3DRS_RANGEFOGENABLE) != FALSE;
        }
        fog_start = Decode_Dword_As_Float(DX8Wrapper::Get_DX8_Render_State(D3DRS_FOGSTART));
        fog_end = Decode_Dword_As_Float(DX8Wrapper::Get_DX8_Render_State(D3DRS_FOGEND));
        const uint32_t fog_color_packed = DX8Wrapper::Get_Fog_Color();
        fog_color_rgb.Set(
            static_cast<float>((fog_color_packed >> 16) & 0xffu) / 255.0f,
            static_cast<float>((fog_color_packed >> 8) & 0xffu) / 255.0f,
            static_cast<float>(fog_color_packed & 0xffu) / 255.0f);
    }

    float fog_config[4] = {
        fog_enabled ? 1.0f : 0.0f,
        fog_start,
        fog_end,
        range_fog ? 1.0f : -1.0f};
    bgfx::setUniform(BgfxRenderer::Get_Fog_Config_Uniform(), fog_config);

    float fog_color[4] = {
        fog_color_rgb.X,
        fog_color_rgb.Y,
        fog_color_rgb.Z,
        0.0f};
    bgfx::setUniform(BgfxRenderer::Get_Fog_Color_Uniform(), fog_color);
}

// ubuntu-touch: GPU cost experiments, set from the live test feed ("diag <flags>", ggcphone.cpp):
// 1 skip alpha-tested draws, 2 skip skinned draws, 4 white textures, 8 skip blended draws,
// 16 no alpha test (discard) anywhere, 32 skip draws with a second texture, 64 the full programs for
// every draw (no light programs), 128 skip the other opaque draws
unsigned GgcDiagFlags = 0;

bool Submit_Classified_Draw_Internal(
    const VertexBufferClass &vertex_buffer,
    unsigned vertex_buffer_offset,
    const IndexBufferClass &index_buffer,
    unsigned index_buffer_offset,
    unsigned index_base_offset,
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count,
    TextureClass *const *textures,
    const ShaderClass &shader,
    const VertexMaterialClass *material,
    const MaterialClassification &classification,
    bool receive_shadows,
    uint8_t shadow_cascade_mask,
    bool shadow_only,
    const Matrix4 &world,
    const Matrix4 &view,
    const Matrix4 &projection,
    bool strip,
    const WW3D::LightingSubmitDesc *lighting,
    const WW3D::FixedFunctionStateDesc *render_state)
{
    if (!BgfxRenderer::Is_Initted() || vertex_count == 0 || polygon_count == 0) {
        return false;
    }

    const bool alpha_test_enabled = classification.frag_config[2] >= 0.0f;
    if (GgcDiagFlags != 0 && !shadow_only) {
        const bool diag_blended =
            shader.Get_Src_Blend_Func() != ShaderClass::SRCBLEND_ONE ||
            shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO;
        const bool diag_skinned = BgfxRenderer::Is_Skinned_Vertex_Format(vertex_buffer.Vertex_Format_Info().Get_Vertex_Format());
        const bool diag_two_textures = textures != nullptr && textures[1] != nullptr;
        if (((GgcDiagFlags & 1u) && alpha_test_enabled)
            || ((GgcDiagFlags & 2u) && diag_skinned)
            || ((GgcDiagFlags & 8u) && diag_blended)
            || ((GgcDiagFlags & 32u) && diag_two_textures)
            || ((GgcDiagFlags & 128u) && !diag_blended && !alpha_test_enabled && !diag_skinned)) {
            return true;
        }
    }
    // ubuntu-touch: a texture is loaded on its first use, in the background, and is there a frame or two
    // later; until then Resolve_Texture_Handle stands in white. On a blended or alpha-tested material
    // (muzzle flashes, smoke, sparks, foliage, fences) that was a white rectangle for a frame, so such a
    // draw now waits for its textures: it is left out until they are there. Opaque surfaces keep the
    // white stand-in (left out, they would open a hole onto whatever is behind them).
    if (textures != nullptr) {
        const bool blended =
            shader.Get_Src_Blend_Func() != ShaderClass::SRCBLEND_ONE ||
            shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO;
        if (blended || alpha_test_enabled) {
            bool still_loading = false;
            for (int stage = 0; stage < 2; ++stage) {
                TextureClass *texture = textures[stage];
                if (texture != nullptr && !texture->Is_Initialized()) {
                    TextureLoader::Request_Background_Loading(texture);
                    Note_Texture_Still_Loading(texture, blended ? "blended draw left out" : "alpha-tested draw left out");
                    still_loading = true;
                }
            }
            if (still_loading) {
                return true;
            }
        }
    }
    const bool blend_blocks_shadow_cast =
        shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO && !alpha_test_enabled;
    if (!ShadowMapManager::Is_Enabled() || blend_blocks_shadow_cast) {
        shadow_cascade_mask = 0;
    }
    if (shadow_only && shadow_cascade_mask == 0) {
        return true;
    }

    const auto vertex_buffer_type = vertex_buffer.Type();
    const auto index_buffer_type = index_buffer.Type();
    const bool supported_vertex_buffer =
        vertex_buffer_type == BUFFER_TYPE_RENDER ||
        vertex_buffer_type == BUFFER_TYPE_SORTING ||
        vertex_buffer_type == BUFFER_TYPE_DYNAMIC_RENDER ||
        vertex_buffer_type == BUFFER_TYPE_DYNAMIC_SORTING;
    const bool supported_index_buffer =
        index_buffer_type == BUFFER_TYPE_RENDER ||
        index_buffer_type == BUFFER_TYPE_SORTING ||
        index_buffer_type == BUFFER_TYPE_DYNAMIC_RENDER ||
        index_buffer_type == BUFFER_TYPE_DYNAMIC_SORTING;
    if (!supported_vertex_buffer || !supported_index_buffer) {
        return false;
    }

    const FillMode fill_mode = Resolve_Fill_Mode(render_state);
    const uint32_t submitted_index_count = Resolve_Submitted_Index_Count(fill_mode, strip, polygon_count);
    const unsigned short source_index_count = strip
        ? static_cast<unsigned short>(polygon_count + 2)
        : static_cast<unsigned short>(polygon_count * 3u);

    const bgfx::VertexLayout &layout = Get_Vertex_Layout_For_Buffer(vertex_buffer);

    bool use_direct_vertex_buffer = false;
    if (vertex_buffer_type == BUFFER_TYPE_RENDER) {
        if (!static_cast<const RenderVertexBufferClass &>(vertex_buffer).Ensure_Bgfx_Buffer()) {
            return false;
        }
        use_direct_vertex_buffer = true;
    }

    bool use_direct_index_buffer = false;
    if (vertex_buffer_type == BUFFER_TYPE_RENDER &&
        index_buffer_type == BUFFER_TYPE_RENDER &&
        fill_mode != FillMode::Wireframe &&
        (!strip || fill_mode == FillMode::Points)) {
        if (!static_cast<const RenderIndexBufferClass &>(index_buffer).Ensure_Bgfx_Buffer()) {
            return false;
        }
        use_direct_index_buffer = true;
    }

    WWPerfMonClass::Record_Draw_Call();
    WWPerfMonClass::Record_Submitted_Vertex_Count(vertex_count);
    WWPerfMonClass::Record_Submitted_Index_Count(submitted_index_count);
    WWPerfMonClass::Record_Buffer_Submit(use_direct_vertex_buffer, use_direct_index_buffer);
    if (TheDrawProfile.On()) {
        const int type = static_cast<int>(vertex_buffer_type) & 3;
        ++TheDrawProfile.draws[type][use_direct_vertex_buffer ? 1 : 0];
        if (!use_direct_vertex_buffer) {
            TheDrawProfile.streamBytes[type] += uint64_t(vertex_count) * layout.getStride();
        }
        if (shadow_only) {
            ++TheDrawProfile.shadowOnly;
        }
    }

    bgfx::DynamicVertexBufferHandle stream_vertex_buffer = BGFX_INVALID_HANDLE;
    bgfx::DynamicIndexBufferHandle stream_index_buffer = BGFX_INVALID_HANDLE;
    uint32_t stream_first_vertex = 0;
    uint32_t stream_first_index = 0;
    if (!use_direct_vertex_buffer && vertex_buffer_type == BUFFER_TYPE_DYNAMIC_RENDER) {
        // the whole dynamic buffer, once per frame (see StreamCopy)
        const RenderVertexBufferClass &dynamic_buffer = static_cast<const RenderVertexBufferClass &>(vertex_buffer);
        const uint32_t range_start = vertex_buffer_offset + index_base_offset + min_vertex_index;
        const StreamCopy *copy = nullptr;
        for (const StreamCopy &candidate : StreamCopies) {
            if (candidate.Serial == dynamic_buffer.Get_Serial() && candidate.LayoutHash == layout.m_hash) {
                copy = &candidate;
                break;
            }
        }
        if (copy == nullptr) {
            const uint32_t whole = dynamic_buffer.Get_Vertex_Count();
            StreamCopy added = { dynamic_buffer.Get_Serial(), layout.m_hash, BGFX_INVALID_HANDLE, 0, whole };
            added.Handle = Allocate_Stream_Vertices(layout, whole, added.FirstVertex);
            if (!bgfx::isValid(added.Handle)) {
                return false;
            }
            const bgfx::Memory *vertex_memory = bgfx::alloc(whole * layout.getStride());
            Build_Submission_Vertices(vertex_memory->data, vertex_buffer, 0, 0, 0, static_cast<unsigned short>(whole));
            bgfx::update(added.Handle, added.FirstVertex, vertex_memory);
            StreamCopies.push_back(added);
            copy = &StreamCopies.back();
        }
        if (range_start + vertex_count > copy->VertexCount) {
            return false;
        }
        stream_vertex_buffer = copy->Handle;
        stream_first_vertex = copy->FirstVertex + range_start;
    } else if (!use_direct_vertex_buffer) {
        stream_vertex_buffer = Allocate_Stream_Vertices(layout, vertex_count, stream_first_vertex);
        if (!bgfx::isValid(stream_vertex_buffer)) {
            return false;
        }
        const bgfx::Memory *vertex_memory = bgfx::alloc(vertex_count * layout.getStride());
        Build_Submission_Vertices(
            vertex_memory->data, vertex_buffer,
            vertex_buffer_offset, index_base_offset,
            min_vertex_index, vertex_count);
        bgfx::update(stream_vertex_buffer, stream_first_vertex, vertex_memory);
    }

    if (!use_direct_index_buffer) {
        stream_index_buffer = Allocate_Stream_Indices(submitted_index_count, stream_first_index);
        if (!bgfx::isValid(stream_index_buffer)) {
            return false;
        }
        const bgfx::Memory *index_memory = bgfx::alloc(submitted_index_count * sizeof(uint16_t));
        uint16_t *dest = reinterpret_cast<uint16_t *>(index_memory->data);

        const unsigned short *source_indices = nullptr;
        if (index_buffer_type == BUFFER_TYPE_RENDER || index_buffer_type == BUFFER_TYPE_DYNAMIC_RENDER) {
            source_indices =
                static_cast<const RenderIndexBufferClass &>(index_buffer).Get_Source_Index_Data()
                + index_buffer_offset + start_index;
        } else {
            IndexBufferClass::AppendLockClass index_lock(
                const_cast<IndexBufferClass *>(&index_buffer),
                index_buffer_offset + start_index,
                source_index_count);
            source_indices = index_lock.Get_Index_Array();
            Build_Submission_Indices(dest, source_indices, polygon_count,
                submitted_index_count, min_vertex_index, fill_mode, strip);
            source_indices = nullptr;
        }

        if (source_indices != nullptr) {
            Build_Submission_Indices(dest, source_indices, polygon_count,
                submitted_index_count, min_vertex_index, fill_mode, strip);
        }

        bgfx::update(stream_index_buffer, stream_first_index, index_memory);
    }

    const bool fog_enabled = render_state != nullptr ? render_state->FogEnabled : DX8Wrapper::Get_Fog_Enable();
    const bool has_fog = !shadow_only && fog_enabled && classification.frag_config2[1] != 0.0f;
    const bool has_texgen = !shadow_only && classification.program == MeshShaderProgram::MeshTexgen;
    const bool skinned = BgfxRenderer::Is_Skinned_Vertex_Format(vertex_buffer.Vertex_Format_Info().Get_Vertex_Format());
    const RenderVertexBufferClass *render_vertex_buffer = use_direct_vertex_buffer
        ? &static_cast<const RenderVertexBufferClass &>(vertex_buffer)
        : nullptr;
    if (use_direct_vertex_buffer && use_direct_index_buffer && !has_fog && !has_texgen) {
        WWPerfMonClass::Record_Fast_Submit();
    } else {
        WWPerfMonClass::Record_Slow_Submit();
        WWPerfMonClass::Record_Slow_Submit_Reasons(false, has_fog, has_texgen);
    }

    TextureClass *stage0_texture = textures != nullptr ? textures[0] : nullptr;
    TextureClass *stage1_texture = textures != nullptr ? textures[1] : nullptr;
    const unsigned cull_mode = render_state != nullptr
        ? render_state->CullMode
        : DX8Wrapper::Get_DX8_Render_State(D3DRS_CULLMODE);
    if (!shadow_only) {
        // The shadow path binds its own geometry and cutout state per cascade.
        const Matrix4 world_transform = world.Transpose();
        bgfx::setTransform(&world_transform[0][0]);
        if (use_direct_index_buffer) {
            bgfx::setVertexBuffer(0, render_vertex_buffer->Get_Bgfx_Vertex_Buffer());
        } else if (use_direct_vertex_buffer) {
            const uint32_t start_vertex = vertex_buffer_offset + index_base_offset + min_vertex_index;
            bgfx::setVertexBuffer(
                0, render_vertex_buffer->Get_Bgfx_Vertex_Buffer(),
                start_vertex, vertex_count);
        } else {
            bgfx::setVertexBuffer(0, stream_vertex_buffer, stream_first_vertex, vertex_count);
        }

        if (use_direct_index_buffer) {
            const RenderIndexBufferClass &render_index_buffer = static_cast<const RenderIndexBufferClass &>(index_buffer);
            bgfx::setIndexBuffer(
                render_index_buffer.Get_Bgfx_Index_Buffer(),
                index_buffer_offset + start_index,
                fill_mode == FillMode::Points && strip ? source_index_count : submitted_index_count);
        } else {
            bgfx::setIndexBuffer(stream_index_buffer, stream_first_index, submitted_index_count);
        }

        const bool diag_white = (GgcDiagFlags & 4u) != 0;
        bgfx::setTexture(0, BgfxRenderer::Get_Texture0_Uniform(),
            diag_white ? BgfxRenderer::Get_White_Texture() : Resolve_Texture_Handle(stage0_texture),
            Resolve_Sampler_Flags(stage0_texture, 0));
        bgfx::setTexture(1, BgfxRenderer::Get_Texture1_Uniform(),
            diag_white ? BgfxRenderer::Get_White_Texture() : Resolve_Texture_Handle(stage1_texture),
            Resolve_Sampler_Flags(stage1_texture, 1));
        bgfx::setUniform(BgfxRenderer::Get_Frag_Config_Uniform(), classification.frag_config);

        float frag_config2_copy[4];
        std::memcpy(frag_config2_copy, classification.frag_config2, sizeof(frag_config2_copy));
        if (!fog_enabled) {
            frag_config2_copy[1] = 0.0f;
        }
        bgfx::setUniform(BgfxRenderer::Get_Frag_Config2_Uniform(), frag_config2_copy);
        Apply_Fog_Uniforms(render_state);
        BgfxRenderer::Apply_Lighting_Uniforms(classification, lighting, render_state);
        BgfxRenderer::Apply_Bump_Env_Uniforms(classification, render_state);
        if (classification.program == MeshShaderProgram::MeshTexgen) {
            BgfxRenderer::Apply_Texgen_Uniforms(render_state);
        }

        if (skinned && !BgfxRenderer::Apply_Current_Skinning_Binding()) {
            return false;
        }
        ShadowMapManager::Bind_Shadow_Uniforms(receive_shadows);

        const bool preserve_order =
            shader.Get_Src_Blend_Func() != ShaderClass::SRCBLEND_ONE ||
            shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO;
        uint16_t view_id = BgfxRenderer::Get_View_Id(view, projection, preserve_order);
        BgfxRenderer::Apply_Render_State(
            shader,
            cull_mode != 0x12345678u ? cull_mode : D3DCULL_CW,
            Resolve_Primitive_State(fill_mode));
        // ubuntu-touch: a light program (lighting per vertex) unless the draw receives shadows or its
        // stage 0 is a bump map (BUMPENVMAP, BUMPENVMAPLUMINANCE, DOTPRODUCT3: only fs_mesh does those).
        // GGC_MESH_LITE=0, or "diag 64" from the live test feed: the full programs for every draw.
        static const bool lite_allowed = []() {
            const char *value = std::getenv("GGC_MESH_LITE");
            return value == nullptr || value[0] != '0';
        }();
        const bool lite = lite_allowed && (GgcDiagFlags & 64u) == 0
            && !(ShadowMapManager::Is_Enabled() && receive_shadows)
            && classification.frag_config[0] < 8.5f;
        bgfx::submit(view_id, BgfxRenderer::Get_Mesh_Program(classification.program, skinned,
            classification.frag_config[2] >= 0.0f && (GgcDiagFlags & 16u) == 0, lite));
    }

    // Shadow cast pass
    if (shadow_cascade_mask != 0) {
        const uint32_t shadow_ib_count = fill_mode == FillMode::Points && strip ? source_index_count : submitted_index_count;
        ShadowMapManager::Submit_Shadow_Draws(
            shadow_cascade_mask,
            vertex_buffer, vertex_buffer_offset, index_base_offset,
            min_vertex_index, vertex_count,
            index_buffer, index_buffer_offset, start_index,
            shadow_ib_count,
            use_direct_vertex_buffer, use_direct_index_buffer,
            stream_vertex_buffer, stream_first_vertex,
            stream_index_buffer, stream_first_index,
            world, view,
            alpha_test_enabled ? Resolve_Texture_Handle(stage0_texture) : bgfx::TextureHandle{bgfx::kInvalidHandle},
            alpha_test_enabled ? Resolve_Sampler_Flags(stage0_texture, 0) : 0,
            alpha_test_enabled ? Resolve_Texture_Handle(stage1_texture) : bgfx::TextureHandle{bgfx::kInvalidHandle},
            alpha_test_enabled ? Resolve_Sampler_Flags(stage1_texture, 1) : 0,
            classification, render_state,
            cull_mode != 0x12345678u ? cull_mode : D3DCULL_CW);
    }

    return true;
}

bool Submit_Current_Draw(
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count,
    bool strip,
    bool use_explicit_shadow_flags,
    bool receive_shadows,
    bool cast_shadows)
{
    if (!BgfxRenderer::Is_Initted() || !DX8Wrapper::_Is_Triangle_Draw_Enabled()) {
        return false;
    }

    DX8Wrapper::Apply_Render_State_Changes();

    RenderStateStruct render_state;
    DX8Wrapper::Get_Render_State(render_state);
    if (render_state.vertex_buffer == nullptr || render_state.index_buffer == nullptr) {
        return false;
    }

    Matrix4 projection;
    DX8Wrapper::Get_Transform(D3DTS_PROJECTION, projection);

    const bool resolved_receive_shadows =
        use_explicit_shadow_flags
            ? receive_shadows
            : render_state.shader.Get_Dst_Blend_Func() == ShaderClass::DSTBLEND_ZERO;
    const bool resolved_cast_shadows = use_explicit_shadow_flags ? cast_shadows : false;

    WW3D::FixedFunctionStateDesc fixed_function_state;
    WW3D::Capture_Current_Fixed_Function_State(fixed_function_state, render_state.material);
    WW3D::SubmitLightDesc captured_lights[WW3D::MAX_SUBMIT_LIGHTS];
    WW3D::LightingSubmitDesc captured_lighting;
    WW3D::Capture_Current_Lighting_Submission(captured_lighting, captured_lights, WW3D::MAX_SUBMIT_LIGHTS);

    WW3D::FixedFunctionSubmitDesc submission;
    submission.VertexBuffer = render_state.vertex_buffer;
    submission.VertexBufferOffset = render_state.vba_offset;
    submission.IndexBuffer = render_state.index_buffer;
    submission.IndexBufferOffset = render_state.iba_offset;
    submission.IndexBaseOffset = render_state.index_base_offset;
    submission.StartIndex = start_index;
    submission.PolygonCount = polygon_count;
    submission.MinVertexIndex = min_vertex_index;
    submission.VertexCount = vertex_count;
    submission.Textures[0] = render_state.Textures[0];
    submission.Textures[1] = render_state.Textures[1];
    submission.Material = render_state.material;
    submission.Shader = render_state.shader;
    submission.WorldTransform = render_state.world;
    submission.ViewTransform = render_state.view;
    submission.ProjectionTransform = projection;
    submission.Lighting = &captured_lighting;
    submission.RenderState = &fixed_function_state;
    submission.Strip = strip;
    submission.ReceiveShadows = resolved_receive_shadows;
    submission.ShadowCascadeMask = resolved_cast_shadows ? ShadowMapManager::ALL_CASCADE_MASK : 0;
    return WW3D::Submit_Fixed_Function_Draw(submission);
}
} // anonymous namespace

bool BgfxRenderer::Submit_Current_Fixed_Function_Triangles(
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count)
{
    return Submit_Current_Draw(start_index, polygon_count, min_vertex_index, vertex_count,
        false, false, false, false);
}

bool BgfxRenderer::Submit_Current_Fixed_Function_Triangles(
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count,
    bool receive_shadows,
    bool cast_shadows)
{
    return Submit_Current_Draw(start_index, polygon_count, min_vertex_index, vertex_count,
        false, true, receive_shadows, cast_shadows);
}

bool BgfxRenderer::Submit_Current_Fixed_Function_Strip(
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count)
{
    return Submit_Current_Draw(start_index, polygon_count, min_vertex_index, vertex_count,
        true, false, false, false);
}

bool BgfxRenderer::Submit_Current_Fixed_Function_Strip(
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count,
    bool receive_shadows,
    bool cast_shadows)
{
    return Submit_Current_Draw(start_index, polygon_count, min_vertex_index, vertex_count,
        true, true, receive_shadows, cast_shadows);
}

bool BgfxRenderer::Submit_Classified_Draw(
    const VertexBufferClass &vertex_buffer,
    unsigned vertex_buffer_offset,
    const IndexBufferClass &index_buffer,
    unsigned index_buffer_offset,
    unsigned index_base_offset,
    unsigned short start_index,
    unsigned short polygon_count,
    unsigned short min_vertex_index,
    unsigned short vertex_count,
    TextureClass *const *textures,
    const ShaderClass &shader,
    const VertexMaterialClass *material,
    const MaterialClassification &classification,
    bool receive_shadows,
    uint8_t shadow_cascade_mask,
    bool shadow_only,
    const Matrix4 &world,
    const Matrix4 &view,
    const Matrix4 &projection,
    bool strip,
    const WW3D::LightingSubmitDesc *lighting,
    const WW3D::FixedFunctionStateDesc *render_state)
{
    return Submit_Classified_Draw_Internal(
        vertex_buffer, vertex_buffer_offset,
        index_buffer, index_buffer_offset, index_base_offset,
        start_index, polygon_count,
        min_vertex_index, vertex_count,
        textures, shader, material, classification,
        receive_shadows, shadow_cascade_mask, shadow_only,
        world, view, projection, strip, lighting, render_state);
}

bool BgfxRenderer::Init_Render_Resources()
{
    // This layout matches the dynamic_vertex_format (XYZNDUV2) used by
    // sorting and dynamic buffers copied into the geometry streams.
    FixedFunctionLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord1, 2, bgfx::AttribType::Float)
        .end();

    OverlayVertexLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .end();

    // Shared sampler uniforms
    if (!bgfx::isValid(Texture0Uniform))
        Texture0Uniform = bgfx::createUniform("s_texColor0", bgfx::UniformType::Sampler);
    if (!bgfx::isValid(Texture1Uniform))
        Texture1Uniform = bgfx::createUniform("s_texColor1", bgfx::UniformType::Sampler);

    // Overlay uniforms
    if (!bgfx::isValid(OverlayConfigUniform))
        OverlayConfigUniform = bgfx::createUniform("u_overlayConfig", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MovieYUVConfigUniform))
        MovieYUVConfigUniform = bgfx::createUniform("u_movieYuvConfig", bgfx::UniformType::Vec4);

    // Mesh uniforms — shared by all mesh programs
    if (!bgfx::isValid(MeshFogConfigUniform))
        MeshFogConfigUniform = bgfx::createUniform("u_meshFogConfig", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshFogColorUniform))
        MeshFogColorUniform = bgfx::createUniform("u_meshFogColor", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshFragConfigUniform))
        MeshFragConfigUniform = bgfx::createUniform("u_meshFragConfig", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshFragConfig2Uniform))
        MeshFragConfig2Uniform = bgfx::createUniform("u_meshFragConfig2", bgfx::UniformType::Vec4);

    // Lit-only uniforms
    if (!bgfx::isValid(MeshLitConfigUniform))
        MeshLitConfigUniform = bgfx::createUniform("u_meshLitConfig", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshMaterialAmbientUniform))
        MeshMaterialAmbientUniform = bgfx::createUniform("u_meshMaterialAmbient", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshMaterialDiffuseUniform))
        MeshMaterialDiffuseUniform = bgfx::createUniform("u_meshMaterialDiffuse", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshMaterialEmissiveUniform))
        MeshMaterialEmissiveUniform = bgfx::createUniform("u_meshMaterialEmissive", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshSceneAmbientUniform))
        MeshSceneAmbientUniform = bgfx::createUniform("u_meshSceneAmbient", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshLightPosTypeUniform))
        MeshLightPosTypeUniform = bgfx::createUniform("u_meshLightPosType", bgfx::UniformType::Vec4, MaxSubmitLights);
    if (!bgfx::isValid(MeshLightDirSpotUniform))
        MeshLightDirSpotUniform = bgfx::createUniform("u_meshLightDirSpot", bgfx::UniformType::Vec4, MaxSubmitLights);
    if (!bgfx::isValid(MeshLightDiffuseRangeUniform))
        MeshLightDiffuseRangeUniform = bgfx::createUniform("u_meshLightDiffuseRange", bgfx::UniformType::Vec4, MaxSubmitLights);
    if (!bgfx::isValid(MeshLightAmbientAttenUniform))
        MeshLightAmbientAttenUniform = bgfx::createUniform("u_meshLightAmbientAtten", bgfx::UniformType::Vec4, MaxSubmitLights);

    // Bump env map uniforms
    if (!bgfx::isValid(MeshBumpEnvMatUniform))
        MeshBumpEnvMatUniform = bgfx::createUniform("u_meshBumpEnvMat", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshBumpEnvLumUniform))
        MeshBumpEnvLumUniform = bgfx::createUniform("u_meshBumpEnvLum", bgfx::UniformType::Vec4);

    // Texgen-only uniforms
    if (!bgfx::isValid(MeshTexgenModeUniform))
        MeshTexgenModeUniform = bgfx::createUniform("u_meshTexgenMode", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshTexTransformFlagsUniform))
        MeshTexTransformFlagsUniform = bgfx::createUniform("u_meshTexTransformFlags", bgfx::UniformType::Vec4);
    if (!bgfx::isValid(MeshTexTransform0Uniform))
        MeshTexTransform0Uniform = bgfx::createUniform("u_meshTexTransform0", bgfx::UniformType::Mat4);
    if (!bgfx::isValid(MeshTexTransform1Uniform))
        MeshTexTransform1Uniform = bgfx::createUniform("u_meshTexTransform1", bgfx::UniformType::Mat4);
    if (!bgfx::isValid(ShadowMaterialModelViewUniform))
        ShadowMaterialModelViewUniform = bgfx::createUniform("u_shadowMaterialModelView", bgfx::UniformType::Mat4);
    if (!bgfx::isValid(MeshSkinPaletteUniform))
        MeshSkinPaletteUniform = bgfx::createUniform("s_skinPalette", bgfx::UniformType::Sampler);
    if (!bgfx::isValid(MeshSkinPaletteInfoUniform))
        MeshSkinPaletteInfoUniform = bgfx::createUniform("u_skinPaletteInfo", bgfx::UniformType::Vec4);

    if (!bgfx::isValid(WhiteTexture)) {
        constexpr uint32_t white_pixel = 0xffffffffu;
        const bgfx::Memory *texture_memory = bgfx::copy(&white_pixel, sizeof(white_pixel));
        WhiteTexture = bgfx::createTexture2D(
            1, 1, false, 1, bgfx::TextureFormat::BGRA8,
            BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT,
            texture_memory);
    }

    if (!bgfx::isValid(BlackTexture)) {
        constexpr uint32_t black_pixel = 0xff000000u;
        const bgfx::Memory *texture_memory = bgfx::copy(&black_pixel, sizeof(black_pixel));
        BlackTexture = bgfx::createTexture2D(
            1, 1, false, 1, bgfx::TextureFormat::BGRA8,
            BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT,
            texture_memory);
    }

    if (!bgfx::isValid(WhiteTexture) || !bgfx::isValid(BlackTexture))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "BgfxRenderer::Init_Render_Resources failed to create fallback textures");
        return false;
    }

    if (!bgfx::isValid(SkinPaletteTexture)) {
        const bgfx::Caps * caps = bgfx::getCaps();
        if (caps == nullptr || (caps->formats[bgfx::TextureFormat::RGBA32F] & BGFX_CAPS_FORMAT_TEXTURE_2D) == 0) {
            WWDEBUG_SAY(("BgfxRenderer: RGBA32F skin palette textures are unavailable\n"));
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "BgfxRenderer::Init_Render_Resources missing RGBA32F texture support for skin palette");
            return false;
        }

        SkinPaletteTexture = bgfx::createTexture2D(
            SkinPaletteWidth,
            SkinPaletteHeight,
            false,
            1,
            bgfx::TextureFormat::RGBA32F,
            BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP |
                BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
    }

    if (!bgfx::isValid(OverlayProgram))
        OverlayProgram = Load_Program("vs_overlay", "fs_overlay");
    if (!bgfx::isValid(MovieYUVProgram))
        MovieYUVProgram = Load_Program("vs_overlay", "fs_movie_yuv");

    // Mesh programs (2 variants: mesh, mesh_texgen — both share fs_mesh)
    if (!bgfx::isValid(MeshProgram))
        MeshProgram = Load_Program("vs_mesh", "fs_mesh");
    if (!bgfx::isValid(MeshTexgenProgram))
        MeshTexgenProgram = Load_Program("vs_mesh_texgen", "fs_mesh");
    if (!bgfx::isValid(MeshSkinProgram))
        MeshSkinProgram = Load_Program("vs_mesh_skin", "fs_mesh");
    if (!bgfx::isValid(MeshSkinTexgenProgram))
        MeshSkinTexgenProgram = Load_Program("vs_mesh_texgen_skin", "fs_mesh");
    // without the alpha test (missing shader: the programs above serve every draw)
    if (!bgfx::isValid(MeshOpaqueProgram))
        MeshOpaqueProgram = Load_Program("vs_mesh", "fs_mesh_opaque");
    if (!bgfx::isValid(MeshTexgenOpaqueProgram))
        MeshTexgenOpaqueProgram = Load_Program("vs_mesh_texgen", "fs_mesh_opaque");
    if (!bgfx::isValid(MeshSkinOpaqueProgram))
        MeshSkinOpaqueProgram = Load_Program("vs_mesh_skin", "fs_mesh_opaque");
    if (!bgfx::isValid(MeshSkinTexgenOpaqueProgram))
        MeshSkinTexgenOpaqueProgram = Load_Program("vs_mesh_texgen_skin", "fs_mesh_opaque");
    // the light programs (missing shaders: the full programs above serve every draw)
    {
        static const char *const lite_vertex_shaders[2][2] = {
            {"vs_mesh_lite", "vs_mesh_skin_lite"},
            {"vs_mesh_texgen_lite", "vs_mesh_texgen_skin_lite"}};
        for (int texgen = 0; texgen < 2; ++texgen) {
            for (int skinned = 0; skinned < 2; ++skinned) {
                for (int alpha_test = 0; alpha_test < 2; ++alpha_test) {
                    bgfx::ProgramHandle &light = MeshLitePrograms[texgen][skinned][alpha_test];
                    if (!bgfx::isValid(light)) {
                        light = Load_Program(lite_vertex_shaders[texgen][skinned],
                            alpha_test ? "fs_mesh_lite" : "fs_mesh_lite_opaque");
                    }
                }
            }
        }
    }

    // Initialize shadow map system
    const bool shadow_resources_ready =
        ShadowMapManager::Is_Initted() || ShadowMapManager::Init();

    const bool resources_ready = bgfx::isValid(OverlayProgram)
        && bgfx::isValid(MovieYUVProgram)
        && bgfx::isValid(MeshProgram) && bgfx::isValid(MeshTexgenProgram)
        && bgfx::isValid(MeshSkinProgram) && bgfx::isValid(MeshSkinTexgenProgram)
        && bgfx::isValid(SkinPaletteTexture)
        && shadow_resources_ready;
    if (!resources_ready) {
        SDL_LogError(
            SDL_LOG_CATEGORY_APPLICATION,
            "BgfxRenderer::Init_Render_Resources invalid handles overlay=%d movie=%d mesh=%d texgen=%d skin=%d skinTexgen=%d palette=%d shadow=%d",
            bgfx::isValid(OverlayProgram) ? 1 : 0,
            bgfx::isValid(MovieYUVProgram) ? 1 : 0,
            bgfx::isValid(MeshProgram) ? 1 : 0,
            bgfx::isValid(MeshTexgenProgram) ? 1 : 0,
            bgfx::isValid(MeshSkinProgram) ? 1 : 0,
            bgfx::isValid(MeshSkinTexgenProgram) ? 1 : 0,
            bgfx::isValid(SkinPaletteTexture) ? 1 : 0,
            shadow_resources_ready ? 1 : 0);
    }
    return resources_ready;
}

void BgfxRenderer::Shutdown_Render_Resources()
{
    Destroy_Geometry_Streams();
    // Shut down shadow map system before destroying other resources
    ShadowMapManager::Shutdown();

    CurrentSkinPaletteValid = false;
    SkinPaletteEntries.clear();
    NextSkinPaletteRow = 0;

    for (auto &by_texgen : MeshLitePrograms) {
        for (auto &by_skinning : by_texgen) {
            for (bgfx::ProgramHandle &light : by_skinning) {
                Destroy_Program(light);
            }
        }
    }
    Destroy_Program(MeshSkinTexgenOpaqueProgram);
    Destroy_Program(MeshSkinOpaqueProgram);
    Destroy_Program(MeshTexgenOpaqueProgram);
    Destroy_Program(MeshOpaqueProgram);
    Destroy_Program(MeshSkinTexgenProgram);
    Destroy_Program(MeshSkinProgram);
    Destroy_Program(MeshTexgenProgram);
    Destroy_Program(MeshProgram);
    Destroy_Program(MovieYUVProgram);
    Destroy_Program(OverlayProgram);

    auto destroy_uniform = [](bgfx::UniformHandle &h) {
        if (bgfx::isValid(h)) { bgfx::destroy(h); h = BGFX_INVALID_HANDLE; }
    };

    destroy_uniform(ShadowMaterialModelViewUniform);
    destroy_uniform(MeshTexTransform1Uniform);
    destroy_uniform(MeshTexTransform0Uniform);
    destroy_uniform(MeshTexTransformFlagsUniform);
    destroy_uniform(MeshTexgenModeUniform);
    destroy_uniform(MeshSkinPaletteInfoUniform);
    destroy_uniform(MeshSkinPaletteUniform);
    destroy_uniform(MeshBumpEnvLumUniform);
    destroy_uniform(MeshBumpEnvMatUniform);
    destroy_uniform(MeshLightAmbientAttenUniform);
    destroy_uniform(MeshLightDiffuseRangeUniform);
    destroy_uniform(MeshLightDirSpotUniform);
    destroy_uniform(MeshLightPosTypeUniform);
    destroy_uniform(MeshSceneAmbientUniform);
    destroy_uniform(MeshMaterialEmissiveUniform);
    destroy_uniform(MeshMaterialDiffuseUniform);
    destroy_uniform(MeshMaterialAmbientUniform);
    destroy_uniform(MeshLitConfigUniform);
    destroy_uniform(MeshFragConfig2Uniform);
    destroy_uniform(MeshFragConfigUniform);
    destroy_uniform(MeshFogColorUniform);
    destroy_uniform(MeshFogConfigUniform);
    destroy_uniform(MovieYUVConfigUniform);
    destroy_uniform(OverlayConfigUniform);

    if (bgfx::isValid(WhiteTexture)) {
        bgfx::destroy(WhiteTexture);
        WhiteTexture = BGFX_INVALID_HANDLE;
    }

    if (bgfx::isValid(BlackTexture)) {
        bgfx::destroy(BlackTexture);
        BlackTexture = BGFX_INVALID_HANDLE;
    }

    if (bgfx::isValid(SkinPaletteTexture)) {
        bgfx::destroy(SkinPaletteTexture);
        SkinPaletteTexture = BGFX_INVALID_HANDLE;
    }

    destroy_uniform(Texture1Uniform);
    destroy_uniform(Texture0Uniform);
}

bool BgfxRenderer::Update_Platform_Window(void *window_handle)
{
    SDL_Window *window = reinterpret_cast<SDL_Window *>(window_handle);
    bgfx::PlatformData platform_data = {};
    if (!Query_Native_Window(window, platform_data)) {
        return false;
    }

    uint32_t drawable_width = 0;
    uint32_t drawable_height = 0;
    if (!Query_Drawable_Size(window_handle, drawable_width, drawable_height)) {
        return false;
    }

    WindowHandle = window_handle;
    Width = drawable_width;
    Height = drawable_height;
    const SDL_PixelFormatDetails *pixel_details = SDL_GetPixelFormatDetails(SDL_GetWindowPixelFormat(window));
    if (pixel_details != nullptr && pixel_details->bits_per_pixel > 0) {
        BitDepth = pixel_details->bits_per_pixel;
    } else {
        BitDepth = 32;
    }
    Windowed = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0;

    if (IsInitted) {
        platform_data.ndt = PlatformData.ndt;
        platform_data.context = PlatformData.context;
    }

    PlatformData = platform_data;
    bgfx::setPlatformData(platform_data);
    return true;
}

bool BgfxRenderer::Query_Drawable_Size(void *window_handle, uint32_t &width, uint32_t &height)
{
    SDL_Window *window = reinterpret_cast<SDL_Window *>(window_handle);
    int pixel_width = 0;
    int pixel_height = 0;
    if (window == nullptr) {
        return false;
    }

    if (!SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height) || pixel_width <= 0 || pixel_height <= 0) {
        if (!SDL_GetWindowSize(window, &pixel_width, &pixel_height)) {
            return false;
        }
    }

#ifdef __EMSCRIPTEN__
    if (pixel_width <= 0 || pixel_height <= 0) {
        const SDL_PropertiesID window_properties = SDL_GetWindowProperties(window);
        const char *canvas_id = "#canvas";
        if (window_properties != 0) {
            canvas_id = SDL_GetStringProperty(window_properties, SDL_PROP_WINDOW_EMSCRIPTEN_CANVAS_ID_STRING, "#canvas");
        }
        if (canvas_id == nullptr || canvas_id[0] == '\0') {
            canvas_id = "#canvas";
        }

        int canvas_width = 0;
        int canvas_height = 0;
        if (emscripten_get_canvas_element_size(canvas_id, &canvas_width, &canvas_height) == EMSCRIPTEN_RESULT_SUCCESS &&
            canvas_width > 0 && canvas_height > 0) {
            pixel_width = canvas_width;
            pixel_height = canvas_height;
        }
    }

    if (pixel_width <= 0 || pixel_height <= 0) {
        const SDL_PropertiesID window_properties = SDL_GetWindowProperties(window);
        const char *canvas_id = "#canvas";
        if (window_properties != 0) {
            canvas_id = SDL_GetStringProperty(window_properties, SDL_PROP_WINDOW_EMSCRIPTEN_CANVAS_ID_STRING, "#canvas");
        }
        if (canvas_id == nullptr || canvas_id[0] == '\0') {
            canvas_id = "#canvas";
        }

        double css_width = 0.0;
        double css_height = 0.0;
        if (emscripten_get_element_css_size(canvas_id, &css_width, &css_height) == EMSCRIPTEN_RESULT_SUCCESS &&
            css_width > 0.0 && css_height > 0.0) {
            pixel_width = static_cast<int>(std::lround(css_width));
            pixel_height = static_cast<int>(std::lround(css_height));
        }
    }

    if (pixel_width <= 0 || pixel_height <= 0) {
        pixel_width = 1280;
        pixel_height = 720;
    }
#endif

    if (pixel_width <= 0 || pixel_height <= 0) {
        return false;
    }

    // ubuntu-touch: the back buffer keeps the window's pixel size; the game renders and lays out
    // at the logical size of the present transform (rotated and/or scaled), see presentrotation.h.
    PresentTransform.PhysicalWidth = static_cast<uint32_t>(pixel_width);
    PresentTransform.PhysicalHeight = static_cast<uint32_t>(pixel_height);
    if (Present_Transform_Active()) {
        int logical_width = 0;
        int logical_height = 0;
        GgcPresentRotation::LogicalSize(pixel_width, pixel_height, logical_width, logical_height);
        if (logical_width > 0 && logical_height > 0) {
            pixel_width = logical_width;
            pixel_height = logical_height;
        }
    }

    width = static_cast<uint32_t>(pixel_width);
    height = static_cast<uint32_t>(pixel_height);
    return true;
}

void BgfxRenderer::Apply_Clear(bool clear_color, bool clear_depth, float red, float green, float blue)
{
    Flush_Overlay_Submission_Queue();
    Clear_Overlay_Submission_Queue();

    // A clear starts a new logical bgfx pass. Keep view IDs monotonic for the frame,
    // but stop reusing cached camera views across pass boundaries.
    Invalidate_Configured_Views();

    uint16_t clear_flags = 0;
    if (clear_color) {
        clear_flags |= BGFX_CLEAR_COLOR;
    }
    if (clear_depth) {
        clear_flags |= BGFX_CLEAR_DEPTH;
    }

    const uint8_t clear_r = static_cast<uint8_t>(red * 255.0f);
    const uint8_t clear_g = static_cast<uint8_t>(green * 255.0f);
    const uint8_t clear_b = static_cast<uint8_t>(blue * 255.0f);
    const uint32_t clear_rgba = (static_cast<uint32_t>(clear_r) << 24)
        | (static_cast<uint32_t>(clear_g) << 16)
        | (static_cast<uint32_t>(clear_b) << 8)
        | 0xffu;

    const uint16_t clear_view_id = Acquire_View(bgfx::ViewMode::Sequential, "Clear");
    bgfx::setViewClear(clear_view_id, clear_flags, clear_rgba, 1.0f, 0);
    bgfx::setViewFrameBuffer(clear_view_id, Get_Current_Frame_Buffer());
    bgfx::setViewRect(
        clear_view_id,
        static_cast<uint16_t>(PendingViewportX),
        static_cast<uint16_t>(PendingViewportY),
        static_cast<uint16_t>(PendingViewportWidth),
        static_cast<uint16_t>(PendingViewportHeight));
    bgfx::touch(clear_view_id);
}

bgfx::ShaderHandle BgfxRenderer::Load_Shader(const char *shader_name)
{
    if (shader_name == nullptr || shader_name[0] == '\0') {
        return BGFX_INVALID_HANDLE;
    }

#ifndef RENEGADE_WW3D2_SHADER_DIR
#define RENEGADE_WW3D2_SHADER_DIR ""
#endif

    const char *profile_directory = Get_Shader_Profile_Directory();
    const std::string shader_directory = std::string(RENEGADE_WW3D2_SHADER_DIR)
        + "/"
        + profile_directory
        + "/";

    std::string shader_path = shader_directory + shader_name + ".bin";
    // Generated shader binaries are small, dedicated resources. General game
    // files (including MIX archives and movies) continue using seekable streams.
    size_t shader_size = 0;
    void *shader_data = SDL_EMFS_LoadFile(renegade_osdep::Game_File_Context(), SDL_EMFS_ROOT_USER, shader_path.c_str(), &shader_size);
    if (shader_data == nullptr) {
        shader_path = shader_directory + shader_name + ".sc.bin";
        shader_data = SDL_EMFS_LoadFile(renegade_osdep::Game_File_Context(), SDL_EMFS_ROOT_USER, shader_path.c_str(), &shader_size);
    }
    if (shader_data == nullptr) {
        WWDEBUG_SAY(("BgfxRenderer::Load_Shader unable to open '%s'\n", shader_path.c_str()));
        return BGFX_INVALID_HANDLE;
    }

    if (shader_size == 0) {
        SDL_free(shader_data);
        WWDEBUG_SAY(("BgfxRenderer::Load_Shader invalid shader size for '%s'\n", shader_path.c_str()));
        return BGFX_INVALID_HANDLE;
    }

    const bgfx::Memory *shader_memory = bgfx::copy(shader_data, static_cast<uint32_t>(shader_size));
    SDL_free(shader_data);
    return bgfx::createShader(shader_memory);
}

// ubuntu-touch: the live test feed's "diag <flags>" (ggcphone.cpp), see GgcDiagFlags
void Bgfx_Set_Diag_Flags(unsigned flags)
{
    GgcDiagFlags = flags;
}
