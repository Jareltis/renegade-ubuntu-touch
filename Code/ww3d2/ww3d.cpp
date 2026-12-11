/*
**	Command & Conquer Renegade(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : WW3D                                                         *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/ww3d2/ww3d.cpp                               $*
 *                                                                                             *
 *                       Author:: Greg_h                                                       *
 *                                                                                             *
 *                     $Modtime:: 2/14/02 3:00p                                               $*
 *                                                                                             *
 *                    $Revision:: 97                                                          $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   WW3D::Init -- Initialize the WW3D Library                                                 *
 *   WW3D::Shutdown -- shutdown the WW3D Library                                               *
 *   WW3D::Set_Render_Device -- set the render device being currently used                     *
 *   WW3D::Set_Next_Render_Device -- just go to the next device in the list                    *
 *   WW3D::Set_Device_Resolution -- set the current resolution and bitdepth                    *
 *   WW3D::Get_Render_Device -- Get the index of the current render device                     *
 *   WW3D::Get_Render_Device_Desc -- returns description of the current render device          *
 *   WW3D::Get_Render_Device_Count -- returns the number of render devices available           *
 *   WW3D::Get_Render_Device_Name -- returns the name of the n-th render device                *
 *	  WW3D::Get_Render_Target_Resolution -- get the resolution and bitdepth of the current target*
 *   WW3D::Get_Device_Resolution -- get the current resolution and bitdepth                    *
 *   WW3D::Begin_Render -- mark the start of rendering for a new frame                         *
 *   WW3D::Render -- Render a 3D Scene using the given camera                                  *
 *   WW3D::Render -- Render a single render object                                             *
 *   WW3D::End_Render -- Mark the completion of a frame                                        *
 *   WW3D::Sync -- Time sychronization                                                         *
 *   WW3D::Set_Ext_Swap_Interval -- Sets the swap interval the device should aim sync for.     *
 *   WW3D::Get_Ext_Swap_Interval -- Queries the swap interval the device is aiming sync for.   *
 *   WW3D::Get_Polygon_Mode -- returns the current rendering mode                              *
 *   WW3D::Set_Collision_Box_Display_Mask -- control rendering of collision boxes              *
 *   WW3D::Get_Collision_Box_Display_Mask -- returns the current display mask for collision bo *
 *   WW3D::Normalize_Coordinates -- Convert pixel coords to normalized screen coords 0..1      *
 *   WW3D::Update_Render_Device_Description -- updates the description of the current render d *
 *   WW3D::Make_Screen_Shot -- saves a screenshot with the given base filename                 *
 *   WW3D::Start_Movie_Capture -- begins dumping frames to a movie                             *
 *   WW3D::Stop_Movie_Capture -- ends dumping frames to a movie                                *
 *   WW3D::Toggle_Movie_Capture -- toggles movie capture...                                    *
 *   WW3D::Start_Single_Frame_Movie_Capture -- starts capturing a single frame movie           *
 *   WW3D::Capture_Next_Movie_Frame -- tells ww3d to grab another frame for the movie          *
 *   WW3D::Pause_Movie -- pauses/unpauses movie capturing                                      *
 *   WW3D::Is_Movie_Paused -- returns whether the movie capture system is paused               *
 *   WW3D::Is_Recording_Next_Frame -- returns whether the next frame will be dumped to a movie *
 *   WW3D::Is_Movie_Ready -- returns whether the movie capture system is ready                 *
 *   WW3D::Update_Movie_Capture -- dumps the current frame into the movie                      *
 *   WW3D::Get_Movie_Capture_Frame_Rate -- returns the framerate at which the movie is being c *
 *   WW3D::Set_Texture_Reduction -- sets the (hacky) texture reduction factor                  *
 *   WW3D::Get_Texture_Reduction -- gets the (hacky) texture reduction factor                  *
 *   WW3D::Flush_Texture_Cache -- dump all textures from the texture cache                     *
 *   WW3D::Allocate_Debug_Resources -- allocates the debug resources					              *
 *   WW3D::Release_Debug_Resources -- releases the debug resources									  *
 *   WW3D::Get_Last_Frame_Poly_Count -- returns the number of polys submitted in the previous  *
 *   WW3D::Flush -- Process all pending rendering tasks                                        *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */


#include "ww3d.h"
#include "rinfo.h"
#include "assetmgr.h"
#include "boxrobj.h"
#include "predlod.h"
#include "camera.h"
#include "scene.h"
#include "texfcach.h"
#include "registry.h"
#include "segline.h"
#include "shader.h"
#include "vertmaterial.h"
#include "wwdebug.h"
#include "wwprofile.h"
#include "wwmemlog.h"
#include "shattersystem.h"
#include "textureloader.h"
#include "statistics.h"
#include "pointgr.h"
#include "ffactory.h"
#include "ini.h"
#include "dazzle.h"
#include "meshmdl.h"
#include "indexbuffer.h"
#include "vertexbuffer.h"
#include "dx8renderer.h"
#include "render2d.h"
#include "bound.h"
#include "rddesc.h"
#include "vector3i.h"
#include "bgfxrenderer.h"
#include <cstring>
#include <cmath>
#include <cstdio>
#include "dx8wrapper.h"
#include "sortingrenderer.h"
#include "dx8rendererdebugger.h"
#include "thread.h"
#include "dx8texman.h"
#include "formconv.h"
#include "TARGA.H"
#include "animatedsoundmgr.h"
#include "definitionmgr.h"
#ifdef _WIN32
#include <windows.h>
#endif


const char* DAZZLE_INI_FILENAME="DAZZLE.INI";

#define DEFAULT_DEBUG_SHADER_BITS	(		SHADE_CNST(\
												ShaderClass::PASS_LEQUAL,\
												ShaderClass::DEPTH_WRITE_ENABLE,\
												ShaderClass::COLOR_WRITE_ENABLE,\
												ShaderClass::SRCBLEND_ONE,\
												ShaderClass::DSTBLEND_ZERO,\
												ShaderClass::FOG_DISABLE,\
												ShaderClass::GRADIENT_MODULATE,\
												ShaderClass::SECONDARY_GRADIENT_DISABLE,\
												ShaderClass::TEXTURING_DISABLE,\
												ShaderClass::ALPHATEST_DISABLE,\
												ShaderClass::CULL_MODE_ENABLE, \
												ShaderClass::DETAILCOLOR_DISABLE,\
												ShaderClass::DETAILALPHA_DISABLE) )

#define LIGHTMAP_DEBUG_SHADER_BITS	(		SHADE_CNST(\
												ShaderClass::PASS_LEQUAL,\
												ShaderClass::DEPTH_WRITE_ENABLE,\
												ShaderClass::COLOR_WRITE_ENABLE,\
												ShaderClass::SRCBLEND_ONE,\
												ShaderClass::DSTBLEND_ZERO,\
												ShaderClass::FOG_DISABLE,\
												ShaderClass::GRADIENT_DISABLE,\
												ShaderClass::SECONDARY_GRADIENT_DISABLE,\
												ShaderClass::TEXTURING_ENABLE,\
												ShaderClass::ALPHATEST_DISABLE,\
												ShaderClass::CULL_MODE_ENABLE, \
												ShaderClass::DETAILCOLOR_DISABLE,\
												ShaderClass::DETAILALPHA_DISABLE) )



/**********************************************************************************
**
**  WW3D Static Globals
**
***********************************************************************************/

unsigned int											WW3D::SyncTime = 0;
unsigned int											WW3D::PreviousSyncTime = 0;
bool														WW3D::IsSortingEnabled = true;


bool														WW3D::IsInitted = false;
bool														WW3D::IsRendering = false;
bool														WW3D::IsCapturing = false;

bool														WW3D::AreDecalsEnabled = true;
float														WW3D::DecalRejectionDistance = 1000000.0f;

bool														WW3D::AreStaticSortListsEnabled = false;
bool														WW3D::MungeSortOnLoad = false;

float														WW3D::MovieFrameRate = 0.0f;
bool														WW3D::PauseRecord;
bool														WW3D::RecordNextFrame;

int														WW3D::FrameCount = 0;

float														WW3D::DefaultNativeScreenSize = 1.0f;

RefRenderObjListClass *								WW3D::DefaultStaticSortLists = NULL;
RefRenderObjListClass *								WW3D::CurrentStaticSortLists = NULL;
unsigned int											WW3D::MinStaticSortLevel = 1;	// The 0 list is not used
unsigned int											WW3D::MaxStaticSortLevel = MAX_SORT_LEVEL;


VertexMaterialClass *								WW3D::DefaultDebugMaterial  = NULL;
ShaderClass												WW3D::DefaultDebugShader(DEFAULT_DEBUG_SHADER_BITS);
ShaderClass												WW3D::LightmapDebugShader(LIGHTMAP_DEBUG_SHADER_BITS);

bool														WW3D::SnapshotActivated=false;
bool														WW3D::ThumbnailEnabled=true;
bool														WW3D::IsTexturingEnabled=true;

static HWND												_Hwnd = NULL;		// Not a member to hide windows from WW3D users
static int												_TextureReduction = 0;
int														WW3D::LastFrameMemoryAllocations;
int														WW3D::LastFrameMemoryFrees;

int														WW3D::TextureFilter;

bool														WW3D::Lite = false;

/**********************************************************************************
**
**  WW3D Static Functions
**
***********************************************************************************/

namespace
{
	D3DTRANSFORMSTATETYPE To_D3D_Transform(WW3D::RenderTransformType transform)
	{
		switch (transform) {
			case WW3D::RENDER_TRANSFORM_WORLD:
				return D3DTS_WORLD;
			case WW3D::RENDER_TRANSFORM_VIEW:
				return D3DTS_VIEW;
			case WW3D::RENDER_TRANSFORM_PROJECTION:
				return D3DTS_PROJECTION;
		}

		WWASSERT_PRINT(false, "Unexpected WW3D render transform");
		return D3DTS_WORLD;
	}

	unsigned To_D3D_Fill_Mode(WW3D::PolygonFillModeEnum mode)
	{
		switch (mode) {
			case WW3D::POLYGON_FILL_MODE_POINT:
				return D3DFILL_POINT;
			case WW3D::POLYGON_FILL_MODE_WIREFRAME:
				return D3DFILL_WIREFRAME;
			case WW3D::POLYGON_FILL_MODE_SOLID:
				return D3DFILL_SOLID;
		}

		WWASSERT_PRINT(false, "Unexpected WW3D polygon fill mode");
		return D3DFILL_SOLID;
	}
}

bool WW3D::Get_Current_Adapter_Identifier(AdapterIdentifierStruct& identifier)
{
	identifier.VendorId = 0;
	identifier.DeviceId = 0;
	identifier.SubsystemId = 0;
	identifier.Revision = 0;

	if (!DX8Wrapper::Is_Initted()) {
		return false;
	}

	const D3DADAPTER_IDENTIFIER8& adapter = DX8Wrapper::Get_Current_Adapter_Identifier();
	identifier.VendorId = adapter.VendorId;
	identifier.DeviceId = adapter.DeviceId;
	identifier.SubsystemId = adapter.SubSysId;
	identifier.Revision = adapter.Revision;
	return true;
}

bool WW3D::Get_Current_Render_Capabilities(RenderCapabilitiesStruct& capabilities)
{
	capabilities.MaxTextureWidth = 0;
	capabilities.MaxTextureHeight = 0;
	capabilities.MaxTexturesPerPass = 0;
	capabilities.SupportsGamma = false;
	capabilities.SupportsAnisotropicFiltering = false;
	capabilities.CanDoMultiPass = false;

	const DX8Caps* current_caps = DX8Wrapper::Get_Current_Caps();
	if (current_caps == NULL) {
		return false;
	}

	const D3DCAPS8& dx8_caps = current_caps->Get_DX8_Caps();
	capabilities.MaxTextureWidth = dx8_caps.MaxTextureWidth;
	capabilities.MaxTextureHeight = dx8_caps.MaxTextureHeight;
	capabilities.MaxTexturesPerPass = current_caps->Get_Max_Textures_Per_Pass();
	capabilities.SupportsGamma = current_caps->Support_Gamma();
	capabilities.SupportsAnisotropicFiltering = current_caps->Support_Anisotropic_Filtering();
	capabilities.CanDoMultiPass = current_caps->Can_Do_Multi_Pass();
	return true;
}

bool WW3D::Get_Render_Diagnostics(StringClass& diagnostics, bool compact)
{
	diagnostics = "";

	const DX8Caps* current_caps = DX8Wrapper::Get_Current_Caps();
	if (current_caps == NULL) {
		return false;
	}

	diagnostics = compact ? current_caps->Get_Compact_Log() : current_caps->Get_Log();
	return true;
}

void WW3D::Get_Backend_Statistics(BackendStatisticsStruct& statistics)
{
	statistics.DrawCalls = DX8Wrapper::Get_Last_Frame_DX8_Calls();
	statistics.TextureChanges = DX8Wrapper::Get_Last_Frame_Texture_Changes();
	statistics.MatrixChanges = DX8Wrapper::Get_Last_Frame_Matrix_Changes();
	statistics.MaterialChanges = DX8Wrapper::Get_Last_Frame_Material_Changes();
	statistics.VertexBufferChanges = DX8Wrapper::Get_Last_Frame_Vertex_Buffer_Changes();
	statistics.IndexBufferChanges = DX8Wrapper::Get_Last_Frame_Index_Buffer_Changes();
	statistics.LightChanges = DX8Wrapper::Get_Last_Frame_Light_Changes();
	statistics.RenderStateChanges = DX8Wrapper::Get_Last_Frame_Render_State_Changes();
	statistics.TextureStageStateChanges = DX8Wrapper::Get_Last_Frame_Texture_Stage_State_Changes();
}

void WW3D::Set_Output_Gamma(float gamma, float brightness, float contrast, bool calibrate, bool use_limit)
{
	DX8Wrapper::Set_Gamma(gamma, brightness, contrast, calibrate, use_limit);
}

bool WW3D::Is_Device_Ready(void)
{
	return DX8Wrapper::Is_Initted() && !DX8Wrapper::Is_Device_Lost();
}

void WW3D::Set_Geometry_Draw_Mode(GeometryDrawModeEnum mode)
{
	DX8Wrapper::_Enable_Triangle_Draw((mode & GEOMETRY_DRAW_REGULAR) != 0);
	SortingRendererClass::_Enable_Triangle_Draw((mode & GEOMETRY_DRAW_SORTED) != 0);
}

WW3D::GeometryDrawModeEnum WW3D::Get_Geometry_Draw_Mode(void)
{
	unsigned mode = GEOMETRY_DRAW_NONE;
	if (DX8Wrapper::_Is_Triangle_Draw_Enabled()) {
		mode |= GEOMETRY_DRAW_REGULAR;
	}
	if (SortingRendererClass::_Is_Triangle_Draw_Enabled()) {
		mode |= GEOMETRY_DRAW_SORTED;
	}
	return static_cast<GeometryDrawModeEnum>(mode);
}

void WW3D::Enable_Mesh_Debugger(bool enable)
{
	DX8RendererDebugger::Enable(enable);
}

void WW3D::Get_Mesh_Debugger_String(StringClass& output)
{
	DX8RendererDebugger::Get_String(output);
}

void WW3D::Update_Mesh_Debugger(void)
{
	DX8RendererDebugger::Update();
}

void WW3D::Enable_All_Mesh_Debugger_Meshes(void)
{
	DX8RendererDebugger::Enable_All();
}

void WW3D::Enable_Mesh_Debugger_Mesh(unsigned id)
{
	DX8RendererDebugger::Enable_Mesh(id);
}

void WW3D::Disable_All_Mesh_Debugger_Meshes(void)
{
	DX8RendererDebugger::Disable_All();
}

void WW3D::Disable_Mesh_Debugger_Mesh(unsigned id)
{
	DX8RendererDebugger::Disable_Mesh(id);
}

void WW3D::Request_Mesh_Statistics_Log(void)
{
	DX8MeshRendererClass::Request_Log_Statistics();
}

unsigned int WW3D::Convert_Color(const Vector3& color, float alpha)
{
	return DX8Wrapper::Convert_Color(color, alpha);
}

void WW3D::Set_Color_Alpha(float alpha, unsigned int& color)
{
	DX8Wrapper::Set_Alpha(alpha, color);
}

void WW3D::Set_Transform(RenderTransformType transform, const Matrix4& matrix)
{
	DX8Wrapper::Set_Transform(To_D3D_Transform(transform), matrix);
}

void WW3D::Set_Transform(RenderTransformType transform, const Matrix3D& matrix)
{
	DX8Wrapper::Set_Transform(To_D3D_Transform(transform), matrix);
}

void WW3D::Get_Transform(RenderTransformType transform, Matrix4& matrix)
{
	DX8Wrapper::Get_Transform(To_D3D_Transform(transform), matrix);
}

void WW3D::Set_Material(VertexMaterialClass* material)
{
	DX8Wrapper::Set_Material(material);
}

void WW3D::Set_Shader(const ShaderClass& shader)
{
	DX8Wrapper::Set_Shader(shader);
}

void WW3D::Set_Texture(int stage, TextureClass* texture)
{
	DX8Wrapper::Set_Texture(stage, texture);
}

void WW3D::Set_Light_Environment(LightEnvironmentClass* light_environment)
{
	DX8Wrapper::Set_Light_Environment(light_environment);
}

void WW3D::Set_Vertex_Buffer(const VertexBufferClass* vertex_buffer)
{
	DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
}

void WW3D::Set_Vertex_Buffer(const DynamicVBAccessClass& vertex_buffer)
{
	DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
}

void WW3D::Set_Index_Buffer(const IndexBufferClass* index_buffer, unsigned short index_base_offset)
{
	DX8Wrapper::Set_Index_Buffer(index_buffer, index_base_offset);
}

void WW3D::Set_Index_Buffer(const DynamicIBAccessClass& index_buffer, unsigned short index_base_offset)
{
	DX8Wrapper::Set_Index_Buffer(index_buffer, index_base_offset);
}

void WW3D::Capture_Current_Lighting_Submission(LightingSubmitDesc &lighting, SubmitLightDesc *lights, std::uint32_t max_lights)
{
	const unsigned ambient_color = DX8Wrapper::Get_DX8_Render_State(D3DRS_AMBIENT);
	lighting.SceneAmbient.Set(
		static_cast<float>((ambient_color >> 16) & 0xffu) / 255.0f,
		static_cast<float>((ambient_color >> 8) & 0xffu) / 255.0f,
		static_cast<float>(ambient_color & 0xffu) / 255.0f);
	lighting.Lights = lights;
	lighting.LightCount = 0;

	if (lights == NULL || max_lights == 0) {
		return;
	}

	for (unsigned index = 0; index < 4u && lighting.LightCount < max_lights; ++index) {
		if (!DX8Wrapper::Is_Light_Enabled(index)) {
			continue;
		}

		const D3DLIGHT8 &light = DX8Wrapper::Peek_Light(index);
		SubmitLightDesc &submit_light = lights[lighting.LightCount];
		switch (light.Type) {
			case D3DLIGHT_DIRECTIONAL: submit_light.Type = SUBMIT_LIGHT_TYPE_DIRECTIONAL; break;
			case D3DLIGHT_POINT:       submit_light.Type = SUBMIT_LIGHT_TYPE_POINT; break;
			case D3DLIGHT_SPOT:        submit_light.Type = SUBMIT_LIGHT_TYPE_SPOT; break;
			default:                   submit_light.Type = SUBMIT_LIGHT_TYPE_NONE; break;
		}

		if (submit_light.Type == SUBMIT_LIGHT_TYPE_NONE) {
			continue;
		}

		submit_light.Position.Set(light.Position.x, light.Position.y, light.Position.z);
		submit_light.Direction.Set(light.Direction.x, light.Direction.y, light.Direction.z);
		submit_light.Diffuse.Set(light.Diffuse.r, light.Diffuse.g, light.Diffuse.b);
		submit_light.Ambient.Set(light.Ambient.r, light.Ambient.g, light.Ambient.b);
		submit_light.Range = light.Range;
		submit_light.AttenuationStart =
			light.Attenuation1 > 1.0e-6f ? (1.0f / light.Attenuation1) : light.Range;
		submit_light.SpotInnerCos =
			light.Type == D3DLIGHT_SPOT ? std::cos(light.Theta) : -2.0f;
		++lighting.LightCount;
	}
}

void WW3D::Capture_Current_Fixed_Function_State(FixedFunctionStateDesc &state, const VertexMaterialClass *material)
{
	auto decode_dword_as_float = [](unsigned value) -> float {
		float decoded = 0.0f;
		std::memcpy(&decoded, &value, sizeof(decoded));
		return decoded;
	};

	state.CullMode = DX8Wrapper::Get_DX8_Render_State(D3DRS_CULLMODE);
	state.FillMode = DX8Wrapper::Get_DX8_Render_State(D3DRS_FILLMODE);
	state.FogEnabled = DX8Wrapper::Get_Fog_Enable();
	const unsigned fog_color = DX8Wrapper::Get_Fog_Color();
	state.FogColor.Set(
		static_cast<float>((fog_color >> 16) & 0xffu) / 255.0f,
		static_cast<float>((fog_color >> 8) & 0xffu) / 255.0f,
		static_cast<float>(fog_color & 0xffu) / 255.0f);
	state.FogStart = decode_dword_as_float(DX8Wrapper::Get_DX8_Render_State(D3DRS_FOGSTART));
	state.FogEnd = decode_dword_as_float(DX8Wrapper::Get_DX8_Render_State(D3DRS_FOGEND));
	state.RangeFog = DX8Wrapper::Get_DX8_Render_State(D3DRS_RANGEFOGENABLE) != FALSE;

	if (material != NULL) {
		material->Apply_Fixed_Function_State(state);
		return;
	}

	for (unsigned stage = 0; stage < 2u; ++stage) {
		state.TexcoordIndex[stage] = DX8Wrapper::Get_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX);
		state.TextureTransformFlags[stage] = DX8Wrapper::Get_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS);
		state.TextureTransforms[stage] = Matrix4(true);
		if (state.TextureTransformFlags[stage] != D3DTTFF_DISABLE) {
			DX8Wrapper::Get_Transform(
				static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + stage),
				state.TextureTransforms[stage]);
		}
	}

	state.BumpEnvMatrix[0] = decode_dword_as_float(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT00));
	state.BumpEnvMatrix[1] = decode_dword_as_float(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT01));
	state.BumpEnvMatrix[2] = decode_dword_as_float(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT10));
	state.BumpEnvMatrix[3] = decode_dword_as_float(DX8Wrapper::Get_Texture_Stage_State(0, D3DTSS_BUMPENVMAT11));
	state.BumpEnvLuminanceScale = decode_dword_as_float(DX8Wrapper::Get_Texture_Stage_State(1, D3DTSS_BUMPENVLSCALE));
	state.BumpEnvLuminanceOffset = decode_dword_as_float(DX8Wrapper::Get_Texture_Stage_State(1, D3DTSS_BUMPENVLOFFSET));
}

void WW3D::Set_Depth_Bias(unsigned int bias)
{
	DX8Wrapper::Set_DX8_Render_State(D3DRS_ZBIAS, bias);
}

void WW3D::Set_Polygon_Fill_Mode(PolygonFillModeEnum mode)
{
	DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE, To_D3D_Fill_Mode(mode));
}

void WW3D::Insert_Sorted_Triangles(unsigned short start_index, unsigned short polygon_count, unsigned short min_vertex_index, unsigned short vertex_count)
{
	SortingRendererClass::Insert_Triangles(start_index, polygon_count, min_vertex_index, vertex_count);
}

void Dynamic_Draw_Profile_Note(void *caller, unsigned vertex_count);	// bgfxdynamicbuffer.cpp

bool WW3D::Submit_Fixed_Function_Draw(const FixedFunctionSubmitDesc &submission)
{
#if RENEGADE_WITH_BGFX_RENDERER
	if (submission.VertexBuffer == NULL || submission.IndexBuffer == NULL) {
		return false;
	}
	// ubuntu-touch: GGC_DRAW_PROFILE=1 counts the draws whose vertices are copied every frame, by caller
	if (submission.VertexBuffer->Type() != BUFFER_TYPE_RENDER) {
		Dynamic_Draw_Profile_Note(__builtin_return_address(0), submission.VertexCount);
	}

	SubmitLightDesc fallback_lights[MAX_SUBMIT_LIGHTS];
	LightingSubmitDesc fallback_lighting;
	const LightingSubmitDesc *lighting = submission.Lighting;
	if (lighting == NULL && !submission.ShadowOnly) {
		Capture_Current_Lighting_Submission(fallback_lighting, fallback_lights, MAX_SUBMIT_LIGHTS);
		lighting = &fallback_lighting;
	}

	FixedFunctionStateDesc fallback_state;
	const FixedFunctionStateDesc *render_state = submission.RenderState;
	if (render_state == NULL) {
		Capture_Current_Fixed_Function_State(fallback_state, submission.Material);
		render_state = &fallback_state;
	}

	const unsigned fvf = submission.VertexBuffer->Vertex_Format_Info().Get_Vertex_Format();
	const bool has_normals = (fvf & VERTEX_FORMAT_FLAG_NORMAL) != 0u;
	const MaterialClassification classification = BgfxRenderer::Classify_Material(
		submission.Shader,
		submission.Material,
		has_normals);

	return BgfxRenderer::Submit_Classified_Draw(
		*submission.VertexBuffer,
		submission.VertexBufferOffset,
		*submission.IndexBuffer,
		submission.IndexBufferOffset,
		submission.IndexBaseOffset,
		submission.StartIndex,
		submission.PolygonCount,
		submission.MinVertexIndex,
		submission.VertexCount,
		submission.Textures,
		submission.Shader,
		submission.Material,
		classification,
		submission.ReceiveShadows,
		submission.ShadowCascadeMask,
		submission.ShadowOnly,
		submission.WorldTransform,
		submission.ViewTransform,
		submission.ProjectionTransform,
		submission.Strip,
		lighting,
		render_state);
#else
	WWASSERT_PRINT(false, "WW3D::Submit_Fixed_Function_Draw requires the modern renderer backend");
	return false;
#endif
}

bool WW3D::Submit_Current_Triangles(unsigned short start_index, unsigned short polygon_count, unsigned short min_vertex_index, unsigned short vertex_count)
{
#if RENEGADE_WITH_BGFX_RENDERER
	return BgfxRenderer::Submit_Current_Fixed_Function_Triangles(start_index, polygon_count, min_vertex_index, vertex_count);
#else
	WWASSERT_PRINT(false, "WW3D::Submit_Current_Triangles requires the modern renderer backend");
	return false;
#endif
}

bool WW3D::Submit_Current_Triangles(
	unsigned short start_index,
	unsigned short polygon_count,
	unsigned short min_vertex_index,
	unsigned short vertex_count,
	bool receive_shadows,
	bool cast_shadows)
{
#if RENEGADE_WITH_BGFX_RENDERER
	return BgfxRenderer::Submit_Current_Fixed_Function_Triangles(
		start_index,
		polygon_count,
		min_vertex_index,
		vertex_count,
		receive_shadows,
		cast_shadows);
#else
	WWASSERT_PRINT(false, "WW3D::Submit_Current_Triangles requires the modern renderer backend");
	return false;
#endif
}

bool WW3D::Submit_Overlay(const WW3D::OverlaySubmitDesc &submission)
{
#if RENEGADE_WITH_BGFX_RENDERER
	return BgfxRenderer::Submit_Overlay(submission);
#else
	WWASSERT_PRINT(false, "WW3D::Submit_Overlay requires the modern renderer backend");
	return false;
#endif
}

bool WW3D::Submit_YUV_Overlay(const OverlayYUVSubmitDesc &submission)
{
#if RENEGADE_WITH_BGFX_RENDERER
	return BgfxRenderer::Submit_YUV_Overlay(submission);
#else
	WWASSERT_PRINT(false, "WW3D::Submit_YUV_Overlay requires the modern renderer backend");
	return false;
#endif
}

TextureClass *WW3D::Create_Render_Target_Texture(unsigned width, unsigned height, WW3DFormat format)
{
#if RENEGADE_WITH_BGFX_RENDERER
	return BgfxRenderer::Create_Render_Target_Texture(width, height, format);
#else
	return DX8Wrapper::Create_Render_Target(width, height, format);
#endif
}

void WW3D::Reset_Render_Target(void)
{
#if RENEGADE_WITH_BGFX_RENDERER
	BgfxRenderer::Reset_Render_Target();
#else
	DX8Wrapper::Reset_Render_Target();
#endif
}

/***********************************************************************************************
 * WW3D::Init -- Initialize the WW3D Library                                                   *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Init(void *hwnd, char *defaultpal, bool lite)
{
	assert(IsInitted == false);
	WWDEBUG_SAY(("WW3D::Init hwnd = %p\n",hwnd));
	_Hwnd = (HWND)hwnd;
	Lite = lite;

	/*
	** Initialize the renderer backend first so WW3D owns frame lifecycle through bgfx.
	*/
	Init_Renderer_Format_Conversion();
	WWDEBUG_SAY(("Init BgfxRenderer\n"));
	if (!BgfxRenderer::Init(hwnd, lite)) {
		return(WW3D_ERROR_DIRECTX8_INITIALIZATION_FAILED);
	}

	WWDEBUG_SAY(("Init DX8Wrapper\n"));
	if (!DX8Wrapper::Init(_Hwnd, lite)) {
		BgfxRenderer::Shutdown();
		return(WW3D_ERROR_DIRECTX8_INITIALIZATION_FAILED);
	}
	WWDEBUG_SAY(("Allocate Debug Resources\n"));
	Allocate_Debug_Resources();

	/*
	** Initialize the dazzle system
	*/
	if (!lite) {
		WWDEBUG_SAY(("Init Dazzles\n"));
		FileClass * dazzle_ini_file = _TheFileFactory->Get_File(DAZZLE_INI_FILENAME);
		if (dazzle_ini_file) {
			INIClass dazzle_ini(*dazzle_ini_file);
			DazzleRenderObjClass::Init_From_INI(&dazzle_ini);
			_TheFileFactory->Return_File(dazzle_ini_file);
		}
	}
	/*
	** Initialize the default static sort lists
	** Note that DefaultStaticSortLists[0] is unused.
	*/
	DefaultStaticSortLists = new RefRenderObjListClass[MAX_SORT_LEVEL + 1];
	Reset_Current_Static_Sort_Lists_To_Default();

	/*
	** Initialize the animation-triggered sound system
	*/
	if (!lite) {
		if (DefinitionMgrClass::Is_Hash_Ready()) {
			AnimatedSoundMgrClass::Initialize ();
		}
		IsInitted = true;
	}
	WWDEBUG_SAY(("WW3D Init completed\n"));
	return WW3D_ERROR_OK;
}


/***********************************************************************************************
 * WW3D::Shutdown -- shutdown the WW3D Library                                                 *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Shutdown(void)
{
	assert(Lite || IsInitted == true);
//	WWDEBUG_SAY(("WW3D::Shutdown\n"));

	if (IsCapturing) {
		Stop_Movie_Capture();
	}

	/*
	** Free memory in predictive LOD optimizer
	*/
	PredictiveLODOptimizerClass::Free();

	/*
	** Free the DazzleRenderObject class stuff. Whatever it is. ST - 6/11/2001 8:20PM
	*/
	if (!Lite) {
		DazzleRenderObjClass::Deinit ();
	}

	/*
	** Release all of our assets
	*/
	Release_Debug_Resources();
	if (WW3DAssetManager::Get_Instance()) {
		WW3DAssetManager::Get_Instance()->Free_Assets();
	}

	DX8TextureManagerClass::Shutdown();
	if (!Lite) {
		DX8Wrapper::Shutdown();
		BgfxRenderer::Shutdown();
	}

	/*
	** Clear the default static sort lists
	*/
	delete [] DefaultStaticSortLists;

	/*
	** Release the animation-triggered sound data
	*/
	AnimatedSoundMgrClass::Shutdown ();

	IsInitted = false;
	return WW3D_ERROR_OK;
}


/***********************************************************************************************
 * WW3D::Set_Render_Device -- set the render device being currently used                       *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Set_Render_Device( const char * dev_name, int width, int height, int bits, int windowed, bool resize_window )
{
	bool success = DX8Wrapper::Set_Render_Device(dev_name,width,height,bits,windowed,resize_window);
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}


/***********************************************************************************************
 * WW3D::Set_Any_Render_Device -- set any render device you can find                           *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Set_Any_Render_Device( void )
{
	bool success = DX8Wrapper::Set_Any_Render_Device();
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}


/***********************************************************************************************
 * WW3D::Set_Render_Device -- set the render device being currently used                       *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Set_Render_Device(int dev, int width, int height, int bits, int windowed, bool resize_window)
{
	bool success = DX8Wrapper::Set_Render_Device(dev,width,height,bits,windowed,resize_window);
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}


/***********************************************************************************************
 * WW3D::Set_Next_Render_Device -- just go to the next device in the list                      *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/26/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Set_Next_Render_Device(void)
{
	bool success = DX8Wrapper::Set_Next_Render_Device();
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}

/***********************************************************************************************
 * WW3D::Get_Window -- returns the handle of the render window.										  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/28/2001  pds : Created.                                                                 *
 *=============================================================================================*/
void *WW3D::Get_Window( void )
{
	return _Hwnd;
}

/***********************************************************************************************
 * WW3D::Is_Windowed -- returns wether we are currently in a windowed mode                     *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   1/26/2001  gth : Created.                                                                 *
 *=============================================================================================*/
bool WW3D::Is_Windowed( void )
{
	return DX8Wrapper::Is_Windowed();
}

/***********************************************************************************************
 * WW3D::Toggle_Windowed -- Toggle the current render device between	fullscreen and windowed	  *
 *									 mode.  Note:  Its called '_Windowed' to be consistent with the	  *
 *									 other references inside WW3D, a more descriptive name would		  *
 *									 be Toggle_Fullscreen.															  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   1/11/99    PDS : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Toggle_Windowed (void)
{
	bool success = DX8Wrapper::Toggle_Windowed();
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}


/***********************************************************************************************
 * WW3D::Get_Render_Device -- Get the index of the current render device                       *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *   1/25/2001  gth : converted to dx8                                                         *
 *=============================================================================================*/
int WW3D::Get_Render_Device(void)
{
	return DX8Wrapper::Get_Render_Device();
}


/***********************************************************************************************
 * WW3D::Get_Render_Device_Desc -- returns description of the current render device            *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/26/98    GTH : Created.                                                                 *
 *   1/25/2001  gth : converted to dx8                                                         *
 *=============================================================================================*/
const RenderDeviceDescClass & WW3D::Get_Render_Device_Desc(int deviceidx)
{
	return DX8Wrapper::Get_Render_Device_Desc(deviceidx);
}



/***********************************************************************************************
 * WW3D::Get_Render_Device_Count -- returns the number of render devices available             *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *   1/25/2001  gth : converted to DX8                                                         *
 *=============================================================================================*/
const int WW3D::Get_Render_Device_Count(void)
{
	return DX8Wrapper::Get_Render_Device_Count();
}


/***********************************************************************************************
 * WW3D::Get_Render_Device_Name -- returns the name of the n-th render device                  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *   1/25/2001  gth : converted to dx8                                                         *
 *=============================================================================================*/
const char * WW3D::Get_Render_Device_Name(int device_index)
{
	return DX8Wrapper::Get_Render_Device_Name(device_index);
}


/***********************************************************************************************
 * WW3D::Set_Device_Resolution -- set the current resolution and bitdepth                      *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Set_Device_Resolution(int width,int height,int bits,int windowed, bool resize_window)
{
	bool success = DX8Wrapper::Set_Device_Resolution(width,height,bits,windowed,resize_window);

	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}


/***********************************************************************************************
 * WW3D::Get_Render_Target_Resolution -- get the resolution and bitdepth of the current target *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *   1/25/2001  gth : converted to dx8                                                         *
 *=============================================================================================*/
void WW3D::Get_Render_Target_Resolution(int & set_w,int & set_h,int & set_bits,bool & set_windowed)
{
	BgfxRenderer::Get_Render_Target_Resolution(set_w,set_h,set_bits,set_windowed);
}


/***********************************************************************************************
 * WW3D::Get_Device_Resolution -- get the current resolution and bitdepth                      *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *   1/25/2001  gth : converted to dx8                                                         *
 *=============================================================================================*/
void WW3D::Get_Device_Resolution(int & set_w,int & set_h,int & set_bits,bool & set_windowed)
{
	BgfxRenderer::Get_Device_Resolution(set_w,set_h,set_bits,set_windowed);
}


/***********************************************************************************************
 * WW3D::Registry_Save_Render_Device -- Saves settings to Registry
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/3/98    BMG : Created.                                                                 *
 *   1/25/2001  gth : converted to dx8                                                         *
 *=============================================================================================*/
WW3DErrorType WW3D::Registry_Save_Render_Device( const char * sub_key )
{
	bool success = DX8Wrapper::Registry_Save_Render_Device(sub_key);
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}

/***********************************************************************************************
 * WW3D::Registry_Save_Render_Device -- Saves settings to Registry
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/3/98    BMG : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Registry_Save_Render_Device( const char *sub_key, int device, int width, int height, int depth, bool windowed, int texture_depth )
{
	bool success = DX8Wrapper::Registry_Save_Render_Device(sub_key,device,width,height,depth,windowed,texture_depth);
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}


/***********************************************************************************************
 * WW3D::Registry_Load_Render_Device -- Loads settings from Registry
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/3/98    BMG : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Registry_Load_Render_Device( const char * sub_key, bool resize_window )
{
	bool success = DX8Wrapper::Registry_Load_Render_Device(sub_key,resize_window);
	if (success) {
		return WW3D_ERROR_OK;
	} else {
		return WW3D_ERROR_INITIALIZATION_FAILED;
	}
}

bool WW3D::Registry_Load_Render_Device( const char * sub_key, char *device, int device_len, int &width, int &height, int &depth, int &windowed, int &texture_depth)
{
	return DX8Wrapper::Registry_Load_Render_Device(sub_key,device,device_len,width,height,depth,windowed,texture_depth);
}

void WW3D::_Invalidate_Mesh_Cache()
{
	TheDX8MeshRenderer.Invalidate();
}

void WW3D::_Invalidate_Textures()
{
	if (!WW3DAssetManager::Get_Instance()) return;

	TextureLoader::Flush_Pending_Load_Tasks();

	HashTemplateIterator<StringClass,TextureClass*> ite(WW3DAssetManager::Get_Instance()->Texture_Hash());

	// Loop through all the textures in the manager
	for (ite.First();!ite.Is_Done();ite.Next()) {
		// Get the current texture
		TextureClass* tex=ite.Peek_Value();
		tex->Invalidate();
	}
}

void WW3D::Set_Texture_Filter(int texture_filter)
{
	if (texture_filter<0) texture_filter=0;
	if (texture_filter>TextureClass::TEXTURE_FILTER_ANISOTROPIC) texture_filter=TextureClass::TEXTURE_FILTER_ANISOTROPIC;
	TextureFilter=texture_filter;
	TextureClass::_Init_Filters((TextureClass::TextureFilterMode)TextureFilter);
}


/***********************************************************************************************
 * WW3D::Begin_Render -- mark the start of rendering for a new frame                           *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Begin_Render(bool clear,bool clearz,const Vector3 & color, void(*network_callback)(void))
{
	if (!IsInitted) {
		return(WW3D_ERROR_OK);
	}

	WWPROFILE("WW3D::Begin_Render");
	WWASSERT(IsInitted);

	// Memory allocation statistics
	LastFrameMemoryAllocations=WWMemoryLogClass::Get_Allocate_Count();
	LastFrameMemoryFrees=WWMemoryLogClass::Get_Free_Count();
	WWMemoryLogClass::Reset_Counters();

	TextureLoader::Update(network_callback);
//	TextureClass::_Reset_Time_Stamp();
	DynamicVBAccessClass::_Reset(true);
	DynamicIBAccessClass::_Reset(true);
#ifdef WW3D_DX8
	TextureFileClass::Update_Texture_Flash();
#endif //WW3D_DX8
	Debug_Statistics::Begin_Statistics();

	if (IsCapturing && (!PauseRecord || RecordNextFrame)) {
		Update_Movie_Capture();
		RecordNextFrame = false;
	}

	WWASSERT(!IsRendering);
	IsRendering = true;

	// If we want to clear the screen, we need to set the viewport to include the entire screen:
	int width, height, bits;
	bool windowed;
	WW3D::Get_Render_Target_Resolution(width, height, bits, windowed);
	BgfxRenderer::Set_Viewport(0, 0, width, height);
	BgfxRenderer::Begin_Frame(clear, clearz, color.X, color.Y, color.Z);

	return WW3D_ERROR_OK;
}

/***********************************************************************************************
 * WW3D::Render -- Render a list of layers, starting at the back.                              *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   4/2/98    EHC : Created.                                                                  *
 *=============================================================================================*/
WW3DErrorType WW3D::Render(const LayerListClass &LayerList)
{
	if (!IsInitted) {
		return(WW3D_ERROR_OK);
	}

	WWASSERT(IsRendering);

	LayerClass *layer = LayerList.Last();

	while (layer->Is_Valid()) {
		WW3DErrorType result = Render(*layer);

		if (result != WW3D_ERROR_OK) {
			return result;
		}

		layer = layer->Prev();
	}

	return WW3D_ERROR_OK;
}

/***********************************************************************************************
 * WW3D::Render -- Render a Layer                                                              *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   4/2/98    EHC : Created.                                                                  *
 *=============================================================================================*/
WW3DErrorType WW3D::Render(const LayerClass &Layer)
{
	if (!IsInitted) {
		return(WW3D_ERROR_OK);
	}

	WWASSERT(IsRendering);
	return Render(Layer.Scene, Layer.Camera, Layer.Clear, Layer.ClearZ, Layer.ClearColor);

}


/***********************************************************************************************
 * WW3D::Render -- Render a 3D Scene using the given camera                                    *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Render(SceneClass * scene,CameraClass * cam,bool clear,bool clearz,const Vector3 & color)
{
	if (!IsInitted) {
		return(WW3D_ERROR_OK);
	}

	WWPROFILE("WW3D::Render");
	WWMEMLOG(MEM_GAMEDATA);
	WWASSERT(IsInitted);
	WWASSERT(IsRendering);
	WWASSERT(scene);
	WWASSERT(cam);

	cam->On_Frame_Update();
	RenderInfoClass rinfo(*cam);

	// Apply the camera and viewport (including depth range)
	cam->Apply();

	// Clear the viewport
	if (clear || clearz) {
		BgfxRenderer::Clear_View(clear, clearz, color);
	}

	// set the rendering mode
	switch(scene->Get_Polygon_Mode()) {
		case SceneClass::POINT:
			DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_POINT);
			break;
		case SceneClass::LINE:
			DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_WIREFRAME);
			break;
		case SceneClass::FILL:
			DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_SOLID);
			break;
	}

	// Set the global ambient light value here.  If the scene is using the LightEnvironment system
	// this setting will get overriden.
	Vector3 ambient = scene->Get_Ambient_Light();
	DX8Wrapper::Set_DX8_Render_State(D3DRS_AMBIENT, DX8Wrapper::Convert_Color(ambient,0.0f));

	// render the scene

	TheDX8MeshRenderer.Set_Camera(&rinfo.Camera);

	scene->Render(rinfo);

	Flush(rinfo);

	return WW3D_ERROR_OK;
}


/***********************************************************************************************
 * WW3D::Render -- Render a single render object                                               *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   4/4/2001   gth : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::Render(
	RenderObjClass & obj,
	RenderInfoClass & rinfo
)
{
	if (!IsInitted) {
		return(WW3D_ERROR_OK);
	}

	WWPROFILE("WW3D::Render");
	WWASSERT(IsInitted);
	WWASSERT(IsRendering);

	{
		WWPROFILE("On_Frame_Update");
		rinfo.Camera.On_Frame_Update();
	}

	// Apply the camera and viewport (including depth range)
	rinfo.Camera.Apply();

	// set the rendering mode
	DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_SOLID);

	// Install the lighting environment if one is supplied
	if (rinfo.light_environment != NULL && rinfo.lighting_submission == NULL) {
		DX8Wrapper::Set_Light_Environment(rinfo.light_environment);
	}

	// Render the object
	TheDX8MeshRenderer.Set_Camera(&rinfo.Camera);

	obj.Render(rinfo);

	Flush(rinfo);

	return WW3D_ERROR_OK;
}


/***********************************************************************************************
 * WW3D::Flush -- Process all pending rendering tasks                                          *
 *                                                                                             *
 *    NOTE: This normally happens AUTOMATICALLY. The user should almost *NEVER* have to call   *
 *    this function.  Anyway, this function causes all of the deferred rendering systems to    *
 *    actually perform all of their rendering tasks.  This includes the DX8MeshRenderer and    *
 *    the sorting system.                                                                      *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *    Don't call this unless you know what you're doing                                        *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   4/17/2001  gth : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Flush(RenderInfoClass & rinfo)
{
	TheDX8MeshRenderer.Flush();
	WW3D::Render_And_Clear_Static_Sort_Lists(rinfo);
	SortingRendererClass::Flush();
	TheDX8MeshRenderer.Clear_Pending_Delete_Lists();
}


/***********************************************************************************************
 * WW3D::End_Render -- Mark the completion of a frame                                          *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
WW3DErrorType WW3D::End_Render(bool flip_frame)
{
	if (!IsInitted) {
		return(WW3D_ERROR_OK);
	}

	{
		WWPROFILE("WW3D::End_Render");

		assert(IsRendering);
		assert(IsInitted);

		// If sorting renderer flush isn't called from within any of the render functions
		// the sorting arrays will overflow!

		SortingRendererClass::Flush();

		IsRendering = false;
	}

	{
		WWPROFILE("BgfxRenderer::End_Frame");
		if (flip_frame) {
			BgfxRenderer::End_Frame();
		}
	}

	if (flip_frame) {
		FrameCount++;
	}

	{
		WWPROFILE("End_Statistics");
		Debug_Statistics::End_Statistics();
	}
	Activate_Snapshot(false);

	return WW3D_ERROR_OK;
}


/***********************************************************************************************
 * WW3D::Flip_To_Primary                                                                       *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   6/20/01    DEL : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Flip_To_Primary(void)
{
	DX8Wrapper::Flip_To_Primary();
}


/***********************************************************************************************
 * WW3D::Get_Last_Frame_Poly_Count -- returns the number of polys submitted in the previous fr *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/28/99    GTH : Created.                                                                 *
 *=============================================================================================*/
unsigned int WW3D::Get_Last_Frame_Poly_Count(void)
{
	return Debug_Statistics::Get_DX8_Polygons();
}

unsigned int WW3D::Get_Last_Frame_Vertex_Count(void)
{
	return Debug_Statistics::Get_DX8_Vertices();
}


/***********************************************************************************************
 * WW3D::Sync -- Time sychronization                                                           *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/24/98    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Sync(unsigned int sync_time)
{
	PreviousSyncTime = SyncTime;
   SyncTime = sync_time;
}


/***********************************************************************************************
 * WW3D::Set_Ext_Swap_Interval -- Sets the swap interval the device should aim sync for.       *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:   Not supported by all rendering devices.                                         *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/07/98    NH : Created.                                                                  *
 *=============================================================================================*/
void WW3D::Set_Ext_Swap_Interval(long swap)
{
	DX8Wrapper::Set_Swap_Interval(swap);
}


/***********************************************************************************************
 * WW3D::Get_Ext_Swap_Interval -- Queries the swap interval the device is aiming sync for.     *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:   Not supported by all rendering devices.                                         *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/07/98    NH : Created.                                                                  *
 *=============================================================================================*/
long WW3D::Get_Ext_Swap_Interval(void)
{
	return DX8Wrapper::Get_Swap_Interval();
}


/***********************************************************************************************
 * WW3D::Set_Collision_Box_Display_Mask -- control rendering of collision boxes                *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   3/17/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Set_Collision_Box_Display_Mask(int mask)
{
	BoxRenderObjClass::Set_Box_Display_Mask(mask);
}

/***********************************************************************************************
 * WW3D::Get_Collision_Box_Display_Mask -- returns the current display mask for collision boxe *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   6/1/99     GTH : Created.                                                                 *
 *=============================================================================================*/
int WW3D::Get_Collision_Box_Display_Mask(void)
{
	return BoxRenderObjClass::Get_Box_Display_Mask();
}


/***********************************************************************************************
 * WW3D::Normalize_Coordinates -- Convert pixel coords to normalized screen coords 0..1        *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/27/99    EHC : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Normalize_Coordinates(int x, int y, float &fx, float &fy)
{
	// clip the coordinates back into the resolution of the screen
	x = Bound(x, 0, DX8Wrapper::Get_Device_Resolution_Width());
	y = Bound(y, 0, DX8Wrapper::Get_Device_Resolution_Height());

	// now that the coordinates are clipped convert them to their normalized values.
	fx = (float)x / DX8Wrapper::Get_Device_Resolution_Width();
	fy = (float)y / DX8Wrapper::Get_Device_Resolution_Height();
}


/***********************************************************************************************
 * WW3D::Make_Screen_Shot -- saves a screenshot with the given base filename                   *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *   2/26/2001  hy : Updated to DX8                                                            *
 *=============================================================================================*/
void WW3D::Make_Screen_Shot( const char * filename_base )
{
	WWASSERT(!IsRendering);

	char filename[80];

	static int frame_number = 1;

	bool done = false;
	while (!done) {
		sprintf( filename, "%s%.2d.tga", filename_base, frame_number++);
		FileClass*file=_TheFileFactory->Get_File( filename );
		if ( file ) {
			file->Open();
			done = !file->Is_Available();
			_TheFileFactory->Return_File( file );
		} else {
			done = true;
		}
	}

	WWDEBUG_SAY(( "Creating Screen Shot %s\n", filename ));
	BgfxRenderer::Request_Screen_Shot(filename);
}


/***********************************************************************************************
 * WW3D::Start_Movie_Capture -- begins dumping frames to a movie                               *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *   2/26/2001  hy : updated to dx8                                                            *
 *=============================================================================================*/
void WW3D::Start_Movie_Capture( const char * filename_base, float frame_rate )
{
	if (IsCapturing) {
		Stop_Movie_Capture();
	}
	WWASSERT( !IsCapturing);
	MovieFrameRate = frame_rate;

	if (frame_rate == 0.0f) {
		MovieFrameRate = 1.0f;
		PauseRecord = true;
	} else {
		PauseRecord = false;
	}
	RecordNextFrame = false;

	IsCapturing = BgfxRenderer::Start_Movie_Capture(filename_base, MovieFrameRate);
	if (IsCapturing) {
		WWDEBUG_SAY(( "Starting Movie %s\n", filename_base ));
	} else {
		MovieFrameRate = 0.0f;
	}
}


/***********************************************************************************************
 * WW3D::Stop_Movie_Capture -- ends dumping frames to a movie                                  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Stop_Movie_Capture( void )
{
	if (IsCapturing) {
		IsCapturing = false;
		WWDEBUG_SAY(( "Stoping Movie\n" ));
		BgfxRenderer::Stop_Movie_Capture();
		MovieFrameRate = 0.0f;
	}
}


/***********************************************************************************************
 * WW3D::Toggle_Movie_Capture -- toggles movie capture...                                      *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Toggle_Movie_Capture( const char * filename_base, float frame_rate )
{
	if (IsCapturing) {
		Stop_Movie_Capture();
	} else {
		Start_Movie_Capture( filename_base, frame_rate);
	}
}


/***********************************************************************************************
 * WW3D::Start_Single_Frame_Movie_Capture -- starts capturing a single frame movie             *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Start_Single_Frame_Movie_Capture(const char *filename_base)
{
	Start_Movie_Capture(filename_base, 0.0f);
}


/***********************************************************************************************
 * WW3D::Capture_Next_Movie_Frame -- tells ww3d to grab another frame for the movie            *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Capture_Next_Movie_Frame()
{
	RecordNextFrame = true;
}


/***********************************************************************************************
 * WW3D::Pause_Movie -- pauses/unpauses movie capturing                                        *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Pause_Movie(bool mode)
{
	PauseRecord = mode;
}


/***********************************************************************************************
 * WW3D::Is_Movie_Paused -- returns whether the movie capture system is paused                 *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
bool WW3D::Is_Movie_Paused()
{
	return PauseRecord;
}


/***********************************************************************************************
 * WW3D::Is_Recording_Next_Frame -- returns whether the next frame will be dumped to a movie   *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
bool WW3D::Is_Recording_Next_Frame()
{
	return IsCapturing && (!PauseRecord || RecordNextFrame);
}


/***********************************************************************************************
 * WW3D::Is_Movie_Ready -- returns whether the movie capture system is ready                   *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
bool WW3D::Is_Movie_Ready()
{
	return BgfxRenderer::Is_Movie_Capture_Active();
}


/***********************************************************************************************
 * WW3D::Update_Movie_Capture -- dumps the current frame into the movie                        *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *   2/26/2001  hy : Updated to dx8                                                            *
 *=============================================================================================*/
void WW3D::Update_Movie_Capture( void )
{
	WWASSERT( IsCapturing);
	WWPROFILE("WW3D::Update_Movie_Capture");
	WWDEBUG_SAY(( "Updating\n"));
	BgfxRenderer::Write_Latest_Movie_Frame();
}


/***********************************************************************************************
 * WW3D::Get_Movie_Capture_Frame_Rate -- returns the framerate at which the movie is being cap *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
float	WW3D::Get_Movie_Capture_Frame_Rate( void )
{
	if (IsCapturing) {
		return MovieFrameRate;
	}
	return 0;
}


/***********************************************************************************************
 * WW3D::Set_Texture_Reduction -- sets the (hacky) texture reduction factor                    *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   5/19/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void	WW3D::Set_Texture_Reduction( int value )
{
	if (_TextureReduction != value) {
		_TextureReduction=value;
		_Invalidate_Textures();
	}
}


void WW3D::Enable_Texturing(bool b)
{
	if (b==IsTexturingEnabled) return;
	IsTexturingEnabled=b;
//	_Invalidate_Textures();
}


/***********************************************************************************************
 * WW3D::Get_Texture_Reduction -- gets the (hacky) texture reduction factor                    *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/25/99    TSS : Created.                                                                 *
 *=============================================================================================*/
int	WW3D::Get_Texture_Reduction( void )
{
	return _TextureReduction;
}

/***********************************************************************************************
 * WW3D::Peek_Default_Debug_Material -- returns a pointer to the default debug mtl				  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/21/99    GTH : Created.                                                                 *
 *=============================================================================================*/
VertexMaterialClass * WW3D::Peek_Default_Debug_Material(void)
{
#ifdef WWDEBUG
	WWASSERT(DefaultDebugMaterial);
	return DefaultDebugMaterial;
#else
	return NULL;
#endif
}

/***********************************************************************************************
 * WW3D::Peek_Default_Debug_Shader -- returns the default shader for debugging.	              *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/21/99    GTH : Created.                                                                 *
 *=============================================================================================*/
ShaderClass	WW3D::Peek_Default_Debug_Shader(void)
{
	return DefaultDebugShader;
}

/***********************************************************************************************
 * WW3D::Peek_Lightmap_Debug_Shader -- returns the shader for lightmap debugging.              *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/21/99    GTH : Created.                                                                 *
 *=============================================================================================*/
ShaderClass	WW3D::Peek_Lightmap_Debug_Shader(void)
{
	return LightmapDebugShader;
}

/***********************************************************************************************
 * WW3D::Allocate_Debug_Resources -- allocates the debug resources									  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/21/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Allocate_Debug_Resources(void)
{
#ifdef WWDEBUG
	WWASSERT(DefaultDebugMaterial == NULL);
	DefaultDebugMaterial = new VertexMaterialClass;
	DefaultDebugMaterial->Set_Shininess(0.0f);
	DefaultDebugMaterial->Set_Opacity(1.0f);
	DefaultDebugMaterial->Set_Ambient(0,0,0);
	DefaultDebugMaterial->Set_Diffuse(0,0,0);
	DefaultDebugMaterial->Set_Specular(0,0,0);
	DefaultDebugMaterial->Set_Emissive(0,0,0);
#endif
}

/***********************************************************************************************
 * WW3D::Release_Debug_Resources -- releases the debug resources										  *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   7/21/99    GTH : Created.                                                                 *
 *=============================================================================================*/
void WW3D::Release_Debug_Resources(void)
{
#ifdef WWDEBUG
	WWASSERT(DefaultDebugMaterial);
	REF_PTR_RELEASE(DefaultDebugMaterial);
#endif
}


void WW3D::Add_To_Static_Sort_List(RenderObjClass *robj, unsigned int sort_level)
{
	if(sort_level < 1 || sort_level > MAX_SORT_LEVEL) {
		WWASSERT(0);
		return;
	}

	CurrentStaticSortLists[sort_level].Add_Tail(robj, false);

}

void WW3D::Render_And_Clear_Static_Sort_Lists(RenderInfoClass & rinfo)
{
	// The ststic sort lists need to be disabled while we are rendering from them otherwise the
	// Render() function will just dump the objects right back on the same lists.
	bool old_enable = AreStaticSortListsEnabled;
	AreStaticSortListsEnabled = false;

	// We go from higher sort level to lower, since lower sort level means higher priority (in
	// front), so lower sort level meshes need to be rendered later.
	for(unsigned int sort_level = MaxStaticSortLevel; sort_level >= MinStaticSortLevel; sort_level--)
	{
		bool render=false;
		for (	RenderObjClass *robj = CurrentStaticSortLists[sort_level].Remove_Head(); robj;
				robj->Release_Ref(), robj = CurrentStaticSortLists[sort_level].Remove_Head())
		{
			robj->Render(rinfo);
			render=true;
		}
		if (render) TheDX8MeshRenderer.Flush();
	}
	AreStaticSortListsEnabled = old_enable;
}

void WW3D::Enable_Sorting(bool onoff)
{
	IsSortingEnabled = onoff;
	// Have to invalidate mesh rendering system because
	// meshes are put into different fvfs depending on their sort state
	TheDX8MeshRenderer.Invalidate();
}

void WW3D::Override_Current_Static_Sort_Lists(RefRenderObjListClass *sort_list, unsigned int min_sort, unsigned int max_sort)
{
	CurrentStaticSortLists = sort_list;
	if (min_sort <= max_sort) {
		MinStaticSortLevel = min_sort;
		MaxStaticSortLevel = max_sort;
	} else {
		WWASSERT(0);
		MinStaticSortLevel = max_sort;
		MaxStaticSortLevel = min_sort;
	}
}

void WW3D::Reset_Current_Static_Sort_Lists_To_Default(void)
{
	CurrentStaticSortLists = DefaultStaticSortLists;
	MinStaticSortLevel = 1;	// The 0 list is not used
	MaxStaticSortLevel = MAX_SORT_LEVEL;
}
