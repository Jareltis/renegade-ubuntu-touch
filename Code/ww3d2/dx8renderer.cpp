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
 *                 Project Name : ww3d                                                         *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/ww3d2/dx8renderer.cpp                        $*
 *                                                                                             *
 *              Original Author:: Greg Hjelstrom                                               *
 *                                                                                             *
 *                      $Author:: Greg_h                                                      $*
 *                                                                                             *
 *                     $Modtime:: 2/28/02 5:35p                                               $*
 *                                                                                             *
 *                    $Revision:: 111                                                         $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

//#define ENABLE_CATEGORY_LOG
//#define ENABLE_STRIPING

#include "dx8renderer.h"
#include "dx8wrapper.h"
#include "dx8polygonrenderer.h"
#include "vertexbuffer.h"
#include "indexbuffer.h"
#include "bgfxrenderer.h"
#include "shadowmap.h"
#include "vertexformat.h"
#include "dx8caps.h"
#include "dx8rendererdebugger.h"
#include "wwdebug.h"
#include "wwprofile.h"
#include "wwmemlog.h"
#include "rinfo.h"
#include "statistics.h"
#include "meshmdl.h"
#include "vp.h"
#include "decalmsh.h"
#include "matpass.h"
#include "camera.h"
#include "stripoptimizer.h"
#include "meshgeometry.h"
#include "sortingrenderer.h"
#include "hashtemplate.h"
#include "../wwphys/phys.h"
#include <algorithm>
#include <vector>


/*
** Global Instance of the DX8MeshRender
*/
DX8MeshRendererClass TheDX8MeshRenderer;

// ----------------------------------------------------------------------------

static DynamicVectorClass<Vector3>				_TempVertexBuffer;
static DynamicVectorClass<Vector3>				_TempNormalBuffer;

static DynamicVectorClass<DX8TextureCategoryClass *> &Get_Texture_Category_Delete_List()
{
	static auto *delete_list = new DynamicVectorClass<DX8TextureCategoryClass *>();
	return *delete_list;
}

static DynamicVectorClass<DX8FVFCategoryContainer *> &Get_FVF_Category_Container_Delete_List()
{
	static auto *delete_list = new DynamicVectorClass<DX8FVFCategoryContainer *>();
	return *delete_list;
}

static bool Shader_Composites_Into_Shadowed_Surface(const ShaderClass & shader)
{
	switch (shader.Get_Dst_Blend_Func()) {
		case ShaderClass::DSTBLEND_ZERO:
		case ShaderClass::DSTBLEND_SRC_ALPHA:
		case ShaderClass::DSTBLEND_ONE_MINUS_SRC_ALPHA:
			return true;
		default:
			return false;
	}
}

static bool Mesh_Pass_Should_Receive_Shadows(
	const MeshClass & mesh,
	unsigned pass,
	const ShaderClass & shader,
	bool shadows_suppressed)
{
	if (shadows_suppressed) {
		return false;
	}

	const MeshModelClass * model = mesh.Peek_Model();
	const bool prelit_multi_pass =
		model->Get_Flag(MeshGeometryClass::PRELIT_MASK) ==
		MeshGeometryClass::PRELIT_LIGHTMAP_MULTI_PASS;

	if (prelit_multi_pass) {
		return pass == static_cast<unsigned>(model->Get_Pass_Count() - 1);
	}

	return Shader_Composites_Into_Shadowed_Surface(shader);
}

static bool Mesh_Is_Shadow_Only(MeshClass & mesh)
{
	PhysClass * shadow_owner = static_cast<PhysClass *>(mesh.Get_User_Data());
	RenderObjClass * shadow_model =
		(shadow_owner != NULL && shadow_owner->Peek_Model() != NULL) ? shadow_owner->Peek_Model() : &mesh;
	while (shadow_model->Get_Container() != NULL) {
		shadow_model = shadow_model->Get_Container();
	}

	return shadow_model->Casts_Hidden_Shadow() && !shadow_model->Is_Not_Hidden_At_All();
}

static uint8_t Get_Mesh_Shadow_Cascade_Mask(MeshClass &mesh)
{
	const MeshModelClass *model = mesh.Peek_Model();
	// Bind-pose bounds do not contain animated vertices, and billboard draws
	// replace the mesh transform. Preserve all cascades for those paths.
	if (model->Get_Flag(MeshGeometryClass::SKIN) ||
		model->Get_Flag(MeshModelClass::ALIGNED) ||
		model->Get_Flag(MeshModelClass::ORIENTED)) {
		return ShadowMapManager::ALL_CASCADE_MASK;
	}
	return ShadowMapManager::Get_Cascade_Mask(mesh.Get_Bounding_Sphere());
}

/**
** PolyRenderTaskClass
** This is a record of a polyrendere that needs to be rendered
** for this frame.  Since MeshClass instances can share meshmodels
** (and therefore their dx8 polygon renderers) this record contains
** a pointer to the polygon renderer and the MeshClass instance that
** it is being rendered for. 
*/
class PolyRenderTaskClass : public AutoPoolClass<PolyRenderTaskClass, 256>
{
public:
	PolyRenderTaskClass(DX8PolygonRendererClass * p_renderer,MeshClass * p_mesh,bool shadow_only) :
		Renderer(p_renderer),
		Mesh(p_mesh),
		ShadowOnly(shadow_only),
		NextVisible(NULL)
	{
		WWASSERT(Renderer != NULL);
		WWASSERT(Mesh != NULL);
		Mesh->Add_Ref();
	}

	~PolyRenderTaskClass(void)
	{
		Mesh->Release_Ref();
	}

	DX8PolygonRendererClass *	Peek_Polygon_Renderer(void)							{ return Renderer; }
	MeshClass *						Peek_Mesh(void)											{ return Mesh; }
	bool							Is_Shadow_Only(void) const { return ShadowOnly; }

	PolyRenderTaskClass *		Get_Next_Visible(void)									{ return NextVisible; }
	void								Set_Next_Visible(PolyRenderTaskClass * prtc)		{ NextVisible = prtc; }

protected:

	DX8PolygonRendererClass *	Renderer;
	MeshClass *						Mesh;
	bool							ShadowOnly;
	PolyRenderTaskClass *		NextVisible;

};

DEFINE_AUTO_POOL(PolyRenderTaskClass, 256);

/**
** MatPassTaskClass
** This is the record of a material pass that needs to be rendered on
** a particular mesh.  These are linked into the FVF container which
** contains the mesh model.  They are also pooled to remove memory 
** allocation overhead.
*/
class MatPassTaskClass : public AutoPoolClass<MatPassTaskClass, 256>
{
public:
	MatPassTaskClass(MaterialPassClass * pass,MeshClass * mesh) :
		MaterialPass(pass),
		Mesh(mesh),
		NextVisible(NULL)
	{
		WWASSERT(MaterialPass != NULL);
		WWASSERT(Mesh != NULL);
		MaterialPass->Add_Ref();
		Mesh->Add_Ref();
	}

	~MatPassTaskClass(void)
	{
		MaterialPass->Release_Ref();
		Mesh->Release_Ref();
	}
	
	MaterialPassClass *	Peek_Material_Pass(void)							{ return MaterialPass; }
	MeshClass *				Peek_Mesh(void)										{ return Mesh; }
	
	MatPassTaskClass *	Get_Next_Visible(void)								{ return NextVisible; }
	void						Set_Next_Visible(MatPassTaskClass * mpr)		{ NextVisible = mpr; }

private:

	MaterialPassClass *	MaterialPass;
	MeshClass *				Mesh;
	MatPassTaskClass *	NextVisible;
};

DEFINE_AUTO_POOL(MatPassTaskClass, 256);

static bool Mesh_Uses_Alpha_Blending(const MeshModelClass & model)
{
	if (model.Has_Shader_Array(0)) {
		for (int poly_index = 0; poly_index < model.Get_Polygon_Count(); ++poly_index) {
			ShaderClass shader = model.Get_Shader(poly_index,0);
			if (shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO &&
				shader.Get_Alpha_Test() == ShaderClass::ALPHATEST_DISABLE)
			{
				return true;
			}
		}
	} else {
		ShaderClass shader = model.Get_Single_Shader(0);
		if (shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO &&
			shader.Get_Alpha_Test() == ShaderClass::ALPHATEST_DISABLE)
		{
			return true;
		}
	}

	return false;
}

static void Build_Material_Pass_Texture_Array(const MaterialPassClass * pass, TextureClass * textures[MAX_TEXTURE_STAGES])
{
	for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
		textures[stage] = pass->Peek_Texture(stage);
	}
}

static uintptr_t Build_Registered_Draw_Texture_Key(TextureClass * const * textures)
{
	uintptr_t key = 0;
	for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
		const uintptr_t pointer_value = reinterpret_cast<uintptr_t>(textures[stage]);
		key ^= pointer_value + 0x9e3779b9u + (key << 6) + (key >> 2);
	}
	return key;
}

static std::uint64_t Build_Registered_Draw_Pipeline_Key(
	unsigned pass,
	unsigned vertex_format,
	const ShaderClass & shader,
	const MaterialClassification & classification)
{
	std::uint64_t key = 1469598103934665603ull;
	auto mix = [&key](std::uint64_t value) {
		key ^= value + 0x9e3779b97f4a7c15ull + (key << 6) + (key >> 2);
	};

	mix(pass);
	mix(vertex_format);
	mix(shader.Get_Bits());
	mix(static_cast<std::uint64_t>(classification.program));
	return key;
}

static void Resolve_Registered_Draw_Textures(
	const RegisteredRigidMeshDraw & draw,
	const MeshClass & mesh,
	TextureClass * applied_textures[MAX_TEXTURE_STAGES])
{
	for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
		applied_textures[stage] = draw.Textures[stage];
	}
}

static const Matrix3D * Get_Registered_Draw_World_Transform(
	const MeshClass & mesh,
	const CameraClass & camera,
	Matrix3D & tmp_world)
{
	if (mesh.Peek_Model()->Get_Flag(MeshModelClass::ALIGNED)) {
		Vector3 mesh_position;
		Vector3 camera_z_vector;
		camera.Get_Transform().Get_Z_Vector(&camera_z_vector);
		mesh.Get_Transform().Get_Translation(&mesh_position);
		tmp_world.Obj_Look_At(mesh_position,mesh_position + camera_z_vector,0.0f);
		return &tmp_world;
	}

	if (mesh.Peek_Model()->Get_Flag(MeshModelClass::ORIENTED)) {
		Vector3 mesh_position;
		Vector3 camera_position;
		camera.Get_Transform().Get_Translation(&camera_position);
		mesh.Get_Transform().Get_Translation(&mesh_position);
		tmp_world.Obj_Look_At(mesh_position,camera_position,0.0f);
		return &tmp_world;
	}

	if (mesh.Peek_Model()->Get_Flag(MeshModelClass::SKIN)) {
		tmp_world.Make_Identity();
		return &tmp_world;
	}

	return &mesh.Get_Transform();
}

static bool Submit_Registered_Fixed_Function_Draw(
	const VertexBufferClass & vertex_buffer,
	unsigned vertex_buffer_offset,
	const IndexBufferClass & index_buffer,
	unsigned index_buffer_offset,
	unsigned index_base_offset,
	unsigned short start_index,
	unsigned short polygon_count,
	unsigned short min_vertex_index,
	unsigned short vertex_count,
	bool strip,
	TextureClass * const * textures,
	const VertexMaterialClass * material,
	const ShaderClass & shader,
	const MaterialClassification & classification,
	bool receive_shadows,
	uint8_t shadow_cascade_mask,
	bool shadow_only,
	const Matrix4 & world,
	const Matrix4 & view,
	const Matrix4 & projection,
	const WW3D::LightingSubmitDesc * lighting,
	const WW3D::FixedFunctionStateDesc * render_state)
{
	(void)classification;

	WW3D::FixedFunctionSubmitDesc submission;
	submission.VertexBuffer = &vertex_buffer;
	submission.VertexBufferOffset = static_cast<unsigned short>(vertex_buffer_offset);
	submission.IndexBuffer = &index_buffer;
	submission.IndexBufferOffset = static_cast<unsigned short>(index_buffer_offset);
	submission.IndexBaseOffset = static_cast<unsigned short>(index_base_offset);
	submission.StartIndex = start_index;
	submission.PolygonCount = polygon_count;
	submission.MinVertexIndex = min_vertex_index;
	submission.VertexCount = vertex_count;
	submission.Textures[0] = textures[0];
	submission.Textures[1] = textures[1];
	submission.Material = const_cast<VertexMaterialClass *>(material);
	submission.Shader = shader;
	submission.WorldTransform = world;
	submission.ViewTransform = view;
	submission.ProjectionTransform = projection;
	submission.Lighting = lighting;
	submission.RenderState = render_state;
	submission.Strip = strip;
	submission.ReceiveShadows = receive_shadows;
	submission.ShadowCascadeMask = shadow_cascade_mask;
	submission.ShadowOnly = shadow_only;
	return WW3D::Submit_Fixed_Function_Draw(submission);
}

RegisteredRigidMeshDraw::RegisteredRigidMeshDraw()
	:
	Material(NULL),
	PipelineKey(0),
	TextureKey(0),
	MaterialKey(0),
	StartIndex(0),
	PolygonCount(0),
	MinVertexIndex(0),
	VertexCount(0),
	Strip(false),
	Pass(0)
{
	for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
		Textures[stage] = NULL;
	}
}

RegisteredRigidMeshClass::RegisteredRigidMeshClass(const MeshRegKeyStruct & key_,unsigned vertex_format_)
	:
	ref_count(1),
	key(key_),
	vertex_format(vertex_format_),
	vertex_buffer(NULL),
	index_buffer(NULL)
{
}

RegisteredRigidMeshClass::~RegisteredRigidMeshClass()
{
	for (std::vector<RegisteredRigidMeshDraw>::iterator it = draws.begin(); it != draws.end(); ++it) {
		for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
			REF_PTR_RELEASE(it->Textures[stage]);
		}
		REF_PTR_RELEASE(it->Material);
	}

	REF_PTR_RELEASE(vertex_buffer);
	REF_PTR_RELEASE(index_buffer);
}

void RegisteredRigidMeshClass::Add_Ref()
{
	++ref_count;
}

int RegisteredRigidMeshClass::Release_Ref()
{
	return --ref_count;
}

void RegisteredRigidMeshClass::Set_Buffers(VertexBufferClass * vb, IndexBufferClass * ib)
{
	REF_PTR_SET(vertex_buffer,vb);
	REF_PTR_SET(index_buffer,ib);
}

void RegisteredRigidMeshClass::Add_Draw(const RegisteredRigidMeshDraw & draw)
{
	draws.push_back(draw);
	RegisteredRigidMeshDraw & stored_draw = draws.back();
	for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
		if (stored_draw.Textures[stage] != NULL) {
			stored_draw.Textures[stage]->Add_Ref();
		}
	}
	if (stored_draw.Material != NULL) {
		stored_draw.Material->Add_Ref();
	}
}


// ----------------------------------------------------------------------------


inline static bool Equal_Material(const VertexMaterialClass* mat1,const VertexMaterialClass* mat2)
{
	int crc0 = mat1 ? mat1->Get_CRC() : 0;
	int crc1 = mat2 ? mat2->Get_CRC() : 0;
	return (crc0 == crc1);
}



DX8TextureCategoryClass::DX8TextureCategoryClass(
	DX8FVFCategoryContainer* container_,
	TextureClass** texs,
	ShaderClass shd, 
	VertexMaterialClass* mat,
	int pass_)
	:
	pass(pass_),
	shader(shd),
	render_task_head(NULL),
	material(mat),
	container(container_)
{
	WWASSERT(pass>=0);
	WWASSERT(pass<DX8FVFCategoryContainer::MAX_PASSES);

	for (int a=0;a<MAX_TEXTURE_STAGES;++a) {
		textures[a]=NULL;
		REF_PTR_SET(textures[a],texs[a]);
	}

	if (material) material->Add_Ref();

	classification = BgfxRenderer::Classify_Material(shader, material, (container->Get_Vertex_Format() & VERTEX_FORMAT_FLAG_NORMAL) != 0);
}

DX8TextureCategoryClass::~DX8TextureCategoryClass()
{
	// Unregistering the mesh where polygon renderers are connected to kills all polygon renderers
	while (DX8PolygonRendererClass* p_renderer=PolygonRendererList.Get_Head()) {
		TheDX8MeshRenderer.Unregister_Mesh_Type(p_renderer->Get_Mesh_Class());
	}
	for (int a=0;a<MAX_TEXTURE_STAGES;++a) {
		REF_PTR_RELEASE(textures[a]);
	}

	REF_PTR_RELEASE(material);
}

void DX8TextureCategoryClass::Add_Render_Task(DX8PolygonRendererClass * p_renderer,MeshClass * p_mesh,bool shadow_only)
{
	PolyRenderTaskClass * new_prt = new PolyRenderTaskClass(p_renderer,p_mesh,shadow_only);
	new_prt->Set_Next_Visible(render_task_head);
	render_task_head = new_prt;

	container->Add_Visible_Texture_Category(this,pass);
}

bool DX8TextureCategoryClass::Render_Mesh(MeshClass * mesh, VertexBufferClass *vertex_buffer, IndexBufferClass *index_buffer)
{
	if (mesh == NULL || render_task_head == NULL) {
		return false;
	}

	PolyRenderTaskClass * matching_head = NULL;
	PolyRenderTaskClass * matching_tail = NULL;
	PolyRenderTaskClass * remaining_head = NULL;
	PolyRenderTaskClass * remaining_tail = NULL;

	while (render_task_head != NULL) {
		PolyRenderTaskClass * task = render_task_head;
		render_task_head = task->Get_Next_Visible();
		task->Set_Next_Visible(NULL);

		PolyRenderTaskClass *& target_head = task->Peek_Mesh() == mesh ? matching_head : remaining_head;
		PolyRenderTaskClass *& target_tail = task->Peek_Mesh() == mesh ? matching_tail : remaining_tail;
		if (target_tail != NULL) {
			target_tail->Set_Next_Visible(task);
		} else {
			target_head = task;
		}
		target_tail = task;
	}

	render_task_head = remaining_head;
	if (matching_head == NULL) {
		return false;
	}

	PolyRenderTaskClass * saved_head = render_task_head;
	render_task_head = matching_head;
	Render(vertex_buffer, index_buffer);
	render_task_head = saved_head;
	return true;
}

void DX8TextureCategoryClass::Add_Polygon_Renderer(DX8PolygonRendererClass* p_renderer,DX8PolygonRendererClass* add_after_this)
{
	WWASSERT(p_renderer!=NULL);
	WWASSERT(!PolygonRendererList.Contains(p_renderer));

	if (add_after_this != NULL) {
		bool res = PolygonRendererList.Add_After(p_renderer,add_after_this,false);
		WWASSERT(res != NULL);
	} else {
		PolygonRendererList.Add(p_renderer);
	}

	p_renderer->Set_Texture_Category(this);
}

void DX8TextureCategoryClass::Remove_Polygon_Renderer(DX8PolygonRendererClass* p_renderer)
{
	PolygonRendererList.Remove(p_renderer);
	p_renderer->Set_Texture_Category(NULL);
	if (PolygonRendererList.Peek_Head() == NULL) {
		container->Remove_Texture_Category(this);
		Get_Texture_Category_Delete_List().Add(this);
	}
}


void DX8FVFCategoryContainer::Remove_Texture_Category(DX8TextureCategoryClass* tex_category)
{
	for (unsigned pass=0;pass<passes;++pass) {
		texture_category_list[pass].Remove(tex_category);
	}
	for (unsigned pass=0; pass<passes; pass++) {
		// If any of the texture category lists has anything in it, no need to delete this container
		if (texture_category_list[pass].Peek_Head() != NULL) return;
	}
	Get_FVF_Category_Container_Delete_List().Add(this);
}

void DX8FVFCategoryContainer::Add_Visible_Material_Pass(MaterialPassClass * pass,MeshClass * mesh)
{
	MatPassTaskClass * new_mpr = new MatPassTaskClass(pass,mesh);

	if (visible_matpass_head == NULL) {
		WWASSERT(visible_matpass_tail == NULL);
		visible_matpass_head = new_mpr;
	} else {
		WWASSERT(visible_matpass_tail != NULL);
		visible_matpass_tail->Set_Next_Visible(new_mpr);
	}

	visible_matpass_tail = new_mpr;
	AnythingToRender=true;
}

void DX8FVFCategoryContainer::Render_Procedural_Material_Passes(void)
{
	// additional passes
	MatPassTaskClass * mpr = visible_matpass_head;
	while (mpr != NULL) {
		mpr->Peek_Mesh()->Render_Material_Pass(mpr->Peek_Material_Pass(),index_buffer);
		MatPassTaskClass * next_mpr = mpr->Get_Next_Visible();
		
		delete mpr;
		mpr = next_mpr;
	}

	visible_matpass_head = visible_matpass_tail = NULL;
}

void DX8RigidFVFCategoryContainer::Add_Delayed_Visible_Material_Pass(MaterialPassClass * pass, MeshClass * mesh)
{
	MatPassTaskClass * new_mpr = new MatPassTaskClass(pass,mesh);

	if (delayed_matpass_head == NULL) {
		WWASSERT(delayed_matpass_tail == NULL);
		delayed_matpass_head = new_mpr;
	} else {
		WWASSERT(delayed_matpass_tail != NULL);
		delayed_matpass_tail->Set_Next_Visible(new_mpr);
	}

	delayed_matpass_tail = new_mpr;
	AnyDelayedPassesToRender=true;
}

void DX8RigidFVFCategoryContainer::Render_Delayed_Procedural_Material_Passes(void)
{
	if (!Any_Delayed_Passes_To_Render()) return;
	AnyDelayedPassesToRender=false;

	DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
	DX8Wrapper::Set_Index_Buffer(index_buffer,0);

	SNAPSHOT_SAY(("DX8RigidFVFCategoryContainer::Render_Delayed_Procedural_Material_Passes()\n"));

	// additional passes
	MatPassTaskClass * mpr = delayed_matpass_head;
	while (mpr != NULL) {
	
		mpr->Peek_Mesh()->Render_Material_Pass(mpr->Peek_Material_Pass(),index_buffer);
		MatPassTaskClass * next_mpr = mpr->Get_Next_Visible();
		
		delete mpr;
		mpr = next_mpr;
	}

	delayed_matpass_head = delayed_matpass_tail = NULL;
}

void DX8RigidFVFCategoryContainer::Render_Material_Passes_For_Mesh(MeshClass * mesh,MaterialPassClass * const * passes,int pass_count)
{
	if (mesh == NULL || passes == NULL || pass_count <= 0 || vertex_buffer == NULL || index_buffer == NULL) {
		return;
	}

	DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
	DX8Wrapper::Set_Index_Buffer(index_buffer,0);

	for (int pass_index = 0; pass_index < pass_count; ++pass_index) {
		MaterialPassClass * pass = passes[pass_index];
		if (pass != NULL) {
			mesh->Render_Material_Pass(pass,index_buffer);
		}
	}
}


void DX8TextureCategoryClass::Log(bool only_visible)
{
#ifdef ENABLE_CATEGORY_LOG
	StringClass work(255,true);
	work.Format("	DX8TextureCategoryClass\n");
	WWDEBUG_SAY((work));

	StringClass work2(255,true);
	for (int stage=0;stage<MAX_TEXTURE_STAGES;++stage) {
		work2.Format("	texture[%d]: %x (%s)\n", stage, textures[stage], textures[stage] ? textures[stage]->Get_Name() : "-");
		work+=work2;
	}
	work2.Format("	material: %x (%s)\n	shader: %x\n", material, material ? material->Get_Name() : "-", shader);
	work+=work2;
	WWDEBUG_SAY((work));

	work.Format("	%8s %8s %6s %6s %6s %5s %s\n",
		"idx_cnt",
		"poly_cnt",
		"i_offs",
		"min_vi",
		"vi_rng",
		"ident",
		"name");
	WWDEBUG_SAY((work));

	DX8PolygonRendererListIterator it(&PolygonRendererList);
	while (!it.Is_Done()) {
	
		DX8PolygonRendererClass* p_renderer = it.Peek_Obj();

		PolyRenderTaskClass * prtc=render_task_head;
		while (prtc) {
			if (prtc->Peek_Polygon_Renderer()==p_renderer) break;
			prtc = prtc->Get_Next_Visible();
		}

		if (prtc != NULL) {
			WWDEBUG_SAY(("+"));
			p_renderer->Log();
		} else {
			if (!only_visible) {
				WWDEBUG_SAY(("-"));
				p_renderer->Log();
			}
		}
		it.Next();
	}
#endif
}

// ----------------------------------------------------------------------------

DX8FVFCategoryContainer::DX8FVFCategoryContainer(unsigned FVF_,bool sorting_)
	:
	FVF(FVF_),
	sorting(sorting_),
	visible_matpass_head(NULL),
	visible_matpass_tail(NULL),
	index_buffer(0),
	used_indices(0),
	passes(MAX_PASSES),
	uv_coordinate_channels(0),
	AnythingToRender(false),
	AnyDelayedPassesToRender(false)
{
	if ((FVF&D3DFVF_TEX1)==D3DFVF_TEX1) uv_coordinate_channels=1;
	if ((FVF&D3DFVF_TEX2)==D3DFVF_TEX2) uv_coordinate_channels=2;
	if ((FVF&D3DFVF_TEX3)==D3DFVF_TEX3) uv_coordinate_channels=3;
	if ((FVF&D3DFVF_TEX4)==D3DFVF_TEX4) uv_coordinate_channels=4;
	if ((FVF&D3DFVF_TEX5)==D3DFVF_TEX5) uv_coordinate_channels=5;
	if ((FVF&D3DFVF_TEX6)==D3DFVF_TEX6) uv_coordinate_channels=6;
	if ((FVF&D3DFVF_TEX7)==D3DFVF_TEX7) uv_coordinate_channels=7;
	if ((FVF&D3DFVF_TEX8)==D3DFVF_TEX8) uv_coordinate_channels=8;
}

// ----------------------------------------------------------------------------

DX8FVFCategoryContainer::~DX8FVFCategoryContainer()
{
	REF_PTR_RELEASE(index_buffer);

	for (unsigned p=0;p<passes;++p) {
		while (DX8TextureCategoryClass * tex = texture_category_list[p].Remove_Head()) {
			delete tex;
		}
	}
}

unsigned DX8FVFCategoryContainer::Define_FVF(MeshModelClass* mmc,unsigned int * user_lighting,bool enable_lighting)
{
	if ((!!mmc->Get_Flag(MeshGeometryClass::SORT)) && WW3D::Is_Sorting_Enabled()) {
		return dynamic_vertex_format;
	}

	unsigned fvf=D3DFVF_XYZ;

	int tex_coord_count=mmc->Get_UV_Array_Count();

	if (mmc->Get_Color_Array(0,false) || (user_lighting != NULL)) {
		fvf|=D3DFVF_DIFFUSE;
	}
	if (mmc->Get_Color_Array(1,false)) {
		fvf|=D3DFVF_SPECULAR;
	}
	
	switch (tex_coord_count) {
	default:
	case 0:
		break;
	case 1: fvf|=D3DFVF_TEX1; break;
	case 2: fvf|=D3DFVF_TEX2; break;
	case 3: fvf|=D3DFVF_TEX3; break;
	case 4: fvf|=D3DFVF_TEX4; break;
	case 5: fvf|=D3DFVF_TEX5; break;
	case 6: fvf|=D3DFVF_TEX6; break;
	case 7: fvf|=D3DFVF_TEX7; break;
	case 8: fvf|=D3DFVF_TEX8; break;
	}

	if (!mmc->Needs_Vertex_Normals()) {  //enable_lighting || mmc->Get_Flag(MeshModelClass::PRELIT_MASK)) {
		return fvf;
	}

	fvf|=D3DFVF_NORMAL;	// Realtime-lit
	return fvf;
}

// ----------------------------------------------------------------------------

DX8RigidFVFCategoryContainer::DX8RigidFVFCategoryContainer(unsigned FVF,bool sorting_)
	:
	DX8FVFCategoryContainer(FVF,sorting_),
	vertex_buffer(0),
	used_vertices(0),
	delayed_matpass_head(NULL),
	delayed_matpass_tail(NULL)
{
}

// ----------------------------------------------------------------------------

DX8RigidFVFCategoryContainer::~DX8RigidFVFCategoryContainer()
{
	REF_PTR_RELEASE(vertex_buffer);
}

// ----------------------------------------------------------------------------

void DX8RigidFVFCategoryContainer::Log(bool only_visible)
{
#ifdef ENABLE_CATEGORY_LOG
	StringClass work(255,true);
	work.Format("DX8RigidFVFCategoryContainer --------------\n");
	WWDEBUG_SAY((work));
	if (vertex_buffer) {
		StringClass fvfname(255,true);
		vertex_buffer->Vertex_Format_Info().Get_Vertex_Format_Name(fvfname);
		work.Format("VB size (used/total): %d/%d FVF: %s\n",used_vertices,vertex_buffer->Get_Vertex_Count(),fvfname);
		WWDEBUG_SAY((work));
	}
	else {
		WWDEBUG_SAY(("EMPTY VB\n"));
	}
	if (index_buffer) {
		work.Format("IB size (used/total): %d/%d\n",used_indices,index_buffer->Get_Index_Count());
		WWDEBUG_SAY((work));
	}
	else {
		WWDEBUG_SAY(("EMPTY IB\n"));
	}

	for (unsigned p=0;p<passes;++p) {
		WWDEBUG_SAY(("Pass: %d\n",p));

		TextureCategoryListIterator it(&texture_category_list[p]);
		while (!it.Is_Done()) {
			it.Peek_Obj()->Log(only_visible);
			it.Next();
		}
	}
#endif
}

// ----------------------------------------------------------------------------
//
// Generic render function for rigid meshes
//
// ----------------------------------------------------------------------------

void DX8RigidFVFCategoryContainer::Render(void)
{
	if (!Anything_To_Render()) return;
	AnythingToRender=false;

	DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);

	DX8Wrapper::Set_Index_Buffer(index_buffer,0);

	SNAPSHOT_SAY(("DX8RigidFVFCategoryContainer::Render()\n"));
	int zbias=0;
	DX8Wrapper::Set_DX8_ZBias(zbias);
	for (unsigned p=0;p<passes;++p) {
		SNAPSHOT_SAY(("Pass: %d\n",p));
		while (DX8TextureCategoryClass * tex = visible_texture_category_list[p].Remove_Head()) {
			tex->Render(vertex_buffer,index_buffer);
		}
		zbias++;
		if (zbias>15) zbias=15;
		DX8Wrapper::Set_DX8_ZBias(zbias);
	}

	Render_Procedural_Material_Passes();

	DX8Wrapper::Set_DX8_ZBias(0);
}

// ----------------------------------------------------------------------------

bool DX8RigidFVFCategoryContainer::Check_If_Mesh_Fits(MeshModelClass* mmc)
{
	if (!vertex_buffer) return true;	// No VB created - mesh will fit as a new vb will be created when inserting
	unsigned required_vertices=mmc->Get_Vertex_Count();
	unsigned available_vertices=vertex_buffer->Get_Vertex_Count()-used_vertices;
	unsigned required_polygons=mmc->Get_Polygon_Count();
	if (mmc->Get_Gap_Filler()) {
		required_polygons+=mmc->Get_Gap_Filler()->Get_Polygon_Count();
	}
	unsigned required_indices=required_polygons*3*mmc->Get_Pass_Count();
	unsigned available_indices=index_buffer->Get_Index_Count()-used_indices;
	if (
		required_vertices<=available_vertices &&
		(required_indices)<=available_indices) {
		return true;
	}
	return false;
}

// ----------------------------------------------------------------------------

class Vertex_Split_Table
{
	MeshClass* mesh;
	MeshModelClass* mmc;
	bool npatch_enable;
	unsigned polygon_count;
	TriIndex* polygon_array;

	bool allocated_polygon_array;

public:
	Vertex_Split_Table(MeshClass* mesh_)
		:
		mesh(mesh_),
		mmc(NULL),
		npatch_enable(false),
		allocated_polygon_array(false)
	{
		mmc = mesh_->Peek_Model();

		const GapFillerClass* gap_filler=mmc->Get_Gap_Filler();
		polygon_count=mmc->Get_Polygon_Count();
		if (gap_filler) polygon_count+=gap_filler->Get_Polygon_Count();
//		if (mmc->Get_Gap_Filler_Polygon_Count()) {
			allocated_polygon_array=true;
			polygon_array=new TriIndex[polygon_count];
			memcpy(
				polygon_array,
				mmc->Get_Polygon_Array(),
				mmc->Get_Polygon_Count()*sizeof(TriIndex));
			if (gap_filler) {
				memcpy(
					polygon_array+mmc->Get_Polygon_Count(),
					gap_filler->Get_Polygon_Array(),
					gap_filler->Get_Polygon_Count()*sizeof(TriIndex));
			}
//		}
//		else {
//			polygon_array=const_cast<Vector3i*>(mmc->Get_Polygon_Array());
//		}

	}

	~Vertex_Split_Table()
	{
		if (allocated_polygon_array) {
			delete[] polygon_array;
		}
	}

	const Vector3* Get_Vertex_Array() const
	{
		return mmc->Get_Vertex_Array();
	}

	const Vector3* Get_Vertex_Normal_Array() const
	{
		return mmc->Get_Vertex_Normal_Array();
	}

	const unsigned* Get_Color_Array(unsigned index) const
	{
		if ((index == 0) && (mesh->Get_User_Lighting_Array() != NULL)) {
			return mesh->Get_User_Lighting_Array();
		}
		return mmc->Get_Color_Array(index,false);
	}

	const Vector2* Get_UV_Array(unsigned uv_array_index) const
	{
		return mmc->Get_UV_Array_By_Index(uv_array_index);
	}

	unsigned Get_Vertex_Count() const
	{
		return mmc->Get_Vertex_Count();
	}

	unsigned Get_Polygon_Count() const
	{
		return polygon_count;
	}

	unsigned Get_Pass_Count() const
	{
		return mmc->Get_Pass_Count();
	}

	TextureClass* Peek_Texture(unsigned idx,unsigned pass,unsigned stage)
	{
		if (mmc->Has_Texture_Array(pass,stage)) {
			if (idx>=unsigned(mmc->Get_Polygon_Count())) {
				WWASSERT(mmc->Get_Gap_Filler());
				return mmc->Get_Gap_Filler()->Get_Texture_Array(pass,stage)[idx-mmc->Get_Polygon_Count()];
			}
			return mmc->Peek_Texture(idx,pass,stage);
		}
		return mmc->Peek_Single_Texture(pass,stage);
	}

	VertexMaterialClass* Peek_Material(unsigned idx,unsigned pass)
	{
		if (mmc->Has_Material_Array(pass)) {
			if (idx>=unsigned(mmc->Get_Polygon_Count())) {
				WWASSERT(mmc->Get_Gap_Filler());
				return mmc->Get_Gap_Filler()->Get_Material_Array(pass)[idx-mmc->Get_Polygon_Count()];
			}
			return mmc->Peek_Material(mmc->Get_Polygon_Array()[idx][0],pass);
		}
		return mmc->Peek_Single_Material(pass);
	}

	ShaderClass Peek_Shader(unsigned idx,unsigned pass)
	{
		if (mmc->Has_Shader_Array(pass)) {
			ShaderClass shader;
			
			if (idx>=unsigned(mmc->Get_Polygon_Count())) {
				WWASSERT(mmc->Get_Gap_Filler());
				shader=mmc->Get_Gap_Filler()->Get_Shader_Array(pass)[idx-mmc->Get_Polygon_Count()];
			}
			else shader=mmc->Get_Shader(idx,pass);

			if (npatch_enable) {
				shader.Set_NPatch_Enable(ShaderClass::NPATCH_ENABLE);
			}

			return shader;
		}
		if (!npatch_enable) return mmc->Get_Single_Shader(pass);
		ShaderClass shader=mmc->Get_Single_Shader(pass);
		shader.Set_NPatch_Enable(ShaderClass::NPATCH_ENABLE);
		return shader;

	}

	MeshModelClass* Get_Mesh_Model_Class()
	{
		return mmc;
	}

	MeshClass * Get_Mesh_Class()
	{
		return mesh;
	}

	unsigned short* Get_Polygon_Array(unsigned pass)
	{
		return (unsigned short*)polygon_array;
	}
};

// ----------------------------------------------------------------------------

static unsigned Add_Registered_Rigid_Draw(
	RegisteredRigidMeshClass & registration,
	Vertex_Split_Table & split_table,
	TextureClass ** textures,
	VertexMaterialClass * material,
	ShaderClass shader,
	unsigned pass,
	unsigned index_offset)
{
	const int poly_count = split_table.Get_Polygon_Count();
	unsigned polygons = 0;
	for (int i = 0; i < poly_count; ++i) {
		bool all_textures_same = true;
		for (unsigned stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; ++stage) {
			all_textures_same = all_textures_same && (split_table.Peek_Texture(i,pass,stage) == textures[stage]);
		}

		VertexMaterialClass * poly_material = split_table.Peek_Material(i,pass);
		ShaderClass poly_shader = split_table.Peek_Shader(i,pass);
		if (all_textures_same && Equal_Material(poly_material,material) && poly_shader == shader) {
			++polygons;
		}
	}

	if (polygons == 0) {
		return 0;
	}

	IndexBufferClass * index_buffer = registration.Get_Index_Buffer();
	WWASSERT(index_buffer != NULL);
	if (index_buffer == NULL) {
		return 0;
	}

	unsigned index_count = polygons * 3;
#ifndef ENABLE_STRIPING
	bool stripify = false;
#else
	bool stripify = true;
	if (index_buffer->Type() == BUFFER_TYPE_SORTING || index_buffer->Type() == BUFFER_TYPE_DYNAMIC_SORTING) {
		stripify = false;
	}
#endif
	const TriIndex * src_indices = reinterpret_cast<const TriIndex *>(split_table.Get_Polygon_Array(pass));

	RegisteredRigidMeshDraw draw;
	draw.Shader = shader;
	draw.Material = material;
	draw.Pass = pass;

	for (unsigned stage = 0; stage < MAX_TEXTURE_STAGES; ++stage) {
		draw.Textures[stage] = textures[stage];
	}

	unsigned short vmin = 0xffff;
	unsigned short vmax = 0;
	if (stripify) {
		int * triangles = new int[index_count];
		int triangle_index_count = 0;
		for (int i = 0; i < poly_count; ++i) {
			bool all_textures_same = true;
			for (unsigned stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; ++stage) {
				all_textures_same = all_textures_same && (split_table.Peek_Texture(i,pass,stage) == textures[stage]);
			}

			VertexMaterialClass * poly_material = split_table.Peek_Material(i,pass);
			ShaderClass poly_shader = split_table.Peek_Shader(i,pass);
			if (all_textures_same && Equal_Material(poly_material,material) && poly_shader == shader) {
				triangles[triangle_index_count++] = src_indices[i][0];
				triangles[triangle_index_count++] = src_indices[i][1];
				triangles[triangle_index_count++] = src_indices[i][2];
			}
		}

		int * strips = StripOptimizerClass::Stripify(triangles,triangle_index_count / 3);
		delete[] triangles;
		int * strip = StripOptimizerClass::Combine_Strips(strips + 1,strips[0]);
		delete[] strips;

		if (index_count < static_cast<unsigned>(strip[0])) {
			stripify = false;
		} else {
			index_count = strip[0];
			IndexBufferClass::AppendLockClass lock(index_buffer,index_offset,index_count);
			unsigned short * dst_indices = lock.Get_Index_Array();
			for (unsigned i = 0; i < index_count; ++i) {
				const unsigned short idx = static_cast<unsigned short>(strip[i + 1]);
				vmin = MIN(vmin,idx);
				vmax = MAX(vmax,idx);
				*dst_indices++ = idx;
			}
		}

		delete[] strip;
	}

	if (!stripify) {
		index_count = polygons * 3;
		IndexBufferClass::AppendLockClass lock(index_buffer,index_offset,index_count);
		unsigned short * dst_indices = lock.Get_Index_Array();

		for (int i = 0; i < poly_count; ++i) {
			bool all_textures_same = true;
			for (unsigned stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; ++stage) {
				all_textures_same = all_textures_same && (split_table.Peek_Texture(i,pass,stage) == textures[stage]);
			}

			VertexMaterialClass * poly_material = split_table.Peek_Material(i,pass);
			ShaderClass poly_shader = split_table.Peek_Shader(i,pass);
			if (all_textures_same && Equal_Material(poly_material,material) && poly_shader == shader) {
				unsigned short idx = static_cast<unsigned short>(src_indices[i][0]);
				vmin = MIN(vmin,idx);
				vmax = MAX(vmax,idx);
				*dst_indices++ = idx;

				idx = static_cast<unsigned short>(src_indices[i][1]);
				vmin = MIN(vmin,idx);
				vmax = MAX(vmax,idx);
				*dst_indices++ = idx;

				idx = static_cast<unsigned short>(src_indices[i][2]);
				vmin = MIN(vmin,idx);
				vmax = MAX(vmax,idx);
				*dst_indices++ = idx;
			}
		}
	}

	draw.Strip = stripify;
	draw.StartIndex = static_cast<unsigned short>(index_offset);
	draw.PolygonCount = static_cast<unsigned short>(stripify ? index_count - 2 : index_count / 3);
	draw.MinVertexIndex = vmin;
	draw.VertexCount = static_cast<unsigned short>(vmax - vmin + 1);
	draw.Classification = BgfxRenderer::Classify_Material(
		shader,
		material,
		(registration.Get_Vertex_Format() & VERTEX_FORMAT_FLAG_NORMAL) != 0);
	draw.PipelineKey = Build_Registered_Draw_Pipeline_Key(pass,registration.Get_Vertex_Format(),shader,draw.Classification);
	draw.TextureKey = Build_Registered_Draw_Texture_Key(textures);
	draw.MaterialKey = material != NULL
		? (reinterpret_cast<uintptr_t>(material) ^ static_cast<uintptr_t>(material->Get_CRC()))
		: 0;
	registration.Add_Draw(draw);
	return index_count;
}

// ----------------------------------------------------------------------------

void DX8RigidFVFCategoryContainer::Add_Mesh(MeshClass* mesh_)
{
	MeshModelClass * mmc_ = mesh_->Peek_Model();
	WWASSERT(Check_If_Mesh_Fits(mmc_));

	Vertex_Split_Table split_table(mesh_);
	int needed_vertices=split_table.Get_Vertex_Count();

	/*
	** This FVFCategoryContainer doesn't have a vertex buffer yet so allocate one big
	** enough to contain this mesh.
	*/
	if (!vertex_buffer) {
		int vb_size=4000;
		if (vb_size<needed_vertices) vb_size=needed_vertices;
		if (sorting) {
			vertex_buffer=NEW_REF(SortingVertexBufferClass,(vb_size));
			WWASSERT(vertex_buffer->Vertex_Format_Info().Get_Vertex_Format()==FVF);	// Only one sorting FVF type!
		}
		else {
			vertex_buffer=NEW_REF(RenderVertexBufferClass,(
				FVF,
				vb_size,
				RenderVertexBufferClass::USAGE_DEFAULT));
		}
	}

	/*
	** Append this mesh's vertices to the vertex buffer.
	*/

	VertexBufferClass::AppendLockClass l(vertex_buffer,used_vertices,split_table.Get_Vertex_Count());
	const VertexFormatInfoClass fi=vertex_buffer->Vertex_Format_Info();
	unsigned char *vb=(unsigned char*) l.Get_Vertex_Array();
	unsigned int i;
	const Vector3 *locs=split_table.Get_Vertex_Array();
	const Vector3 *norms=split_table.Get_Vertex_Normal_Array();
	const unsigned *diffuse=split_table.Get_Color_Array(0);
	const unsigned *specular=split_table.Get_Color_Array(1);
	for (i=0; i<split_table.Get_Vertex_Count(); i++)
	{
		*(Vector3*)(vb+fi.Get_Location_Offset())=locs[i];
		
		if ((FVF&D3DFVF_NORMAL)==D3DFVF_NORMAL && norms) {
			*(Vector3*)(vb+fi.Get_Normal_Offset())=norms[i];
		}

		if ((FVF&D3DFVF_DIFFUSE)==D3DFVF_DIFFUSE) {
			if (diffuse) {
				*(unsigned int*)(vb+fi.Get_Diffuse_Offset())=diffuse[i];
			} else {
				*(unsigned int*)(vb+fi.Get_Diffuse_Offset()) = 0xFFFFFFFF;
			}
		}
		
		if ((FVF&D3DFVF_SPECULAR)==D3DFVF_SPECULAR) {
			if (specular) {
				*(unsigned int*)(vb+fi.Get_Specular_Offset())=specular[i];
			} else {
				*(unsigned int*)(vb+fi.Get_Specular_Offset()) = 0xFFFFFFFF;
			}
		}

		vb+=fi.Get_Vertex_Size();
	}
	

	/*
	** Append the UV coordinates to the vertex buffer
	*/
	int uvcount = 0;
	if ((FVF&D3DFVF_TEX1) == D3DFVF_TEX1) {
		uvcount = 1;
	}
	if ((FVF&D3DFVF_TEX2) == D3DFVF_TEX2) {
		uvcount = 2;
	}
	if ((FVF&D3DFVF_TEX3) == D3DFVF_TEX3) {
		uvcount = 3;
	}
	if ((FVF&D3DFVF_TEX4) == D3DFVF_TEX4) {
		uvcount = 4;
	}
	if ((FVF&D3DFVF_TEX5) == D3DFVF_TEX5) {
		uvcount = 5;
	}
	if ((FVF&D3DFVF_TEX6) == D3DFVF_TEX6) {
		uvcount = 6;
	}
	if ((FVF&D3DFVF_TEX7) == D3DFVF_TEX7) {
		uvcount = 7;
	}
	if ((FVF&D3DFVF_TEX8) == D3DFVF_TEX8) {
		uvcount = 8;
	}
	
	for (int j=0; j<uvcount; j++) {
		unsigned char *vb=(unsigned char*) l.Get_Vertex_Array();
		const Vector2*uvs=split_table.Get_UV_Array(j);
		if (uvs) {
			for (i=0; i<split_table.Get_Vertex_Count(); i++)
			{
				*(Vector2*)(vb+fi.Get_Tex_Offset(j))=uvs[i];
				vb+=fi.Get_Vertex_Size();
			}		
		}
	}

	Generate_Texture_Categories(split_table,used_vertices);

	used_vertices+=needed_vertices;//vertex_count;
}

void DX8FVFCategoryContainer::Insert_To_Texture_Category(
	Vertex_Split_Table& split_table,
	TextureClass** texs,
	VertexMaterialClass* mat,
	ShaderClass shader,
	int pass,
	unsigned vertex_offset)
{
	/*
	** Try to find a DX8TextureCategoryClass in this FVF container which matches the
	** given textures(one per stage), material and shader combination.
	*/
	bool fit_in_existing_category = false;
	TextureCategoryListIterator it(&texture_category_list[pass]);
	while (!it.Is_Done()) {
		DX8TextureCategoryClass * tex_category=it.Peek_Obj();
		// Compare all stage's textures
		bool all_textures_same = true;
		for (unsigned int stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; stage++) {
			all_textures_same = all_textures_same && (tex_category->Peek_Texture(stage) == texs[stage]);
		}
		if (all_textures_same && Equal_Material(tex_category->Peek_Material(),mat) && tex_category->Get_Shader()==shader) {
			used_indices+=tex_category->Add_Mesh(split_table,vertex_offset,used_indices,index_buffer,pass);
			fit_in_existing_category = true;
			break;
		}
		it.Next();
	}

	if (!fit_in_existing_category) {
		
		DX8TextureCategoryClass * new_tex_category=new DX8TextureCategoryClass(this,texs,shader,mat,pass);
		used_indices+=new_tex_category->Add_Mesh(split_table,vertex_offset,used_indices,index_buffer,pass);
		
		/*
		** Add the texture category object into the list, immediately after any existing
		** texture category object which uses the same texture.  This will result in
		** the list always having matching texture categories next to each other.
		*/
		bool found_similar_category = false;
		TextureCategoryListIterator it(&texture_category_list[pass]);
		while (!it.Is_Done()) {
			// Categorize according to first stage's texture for now
			if (it.Peek_Obj()->Peek_Texture(0) == texs[0]) {
				texture_category_list[pass].Add_After(new_tex_category,it.Peek_Obj());
				found_similar_category = true;
				break;
			}
			it.Next();
		}

		if (!found_similar_category) {
			texture_category_list[pass].Add_Tail(new_tex_category);
		}
	}
}

const unsigned MAX_ADDED_TYPE_COUNT=64;
struct Textures_Material_And_Shader_Booking_Struct
{
	TextureClass* added_textures[MeshMatDescClass::MAX_TEX_STAGES][MAX_ADDED_TYPE_COUNT];
	VertexMaterialClass* added_materials[MAX_ADDED_TYPE_COUNT];
	ShaderClass added_shaders[MAX_ADDED_TYPE_COUNT];
	unsigned added_type_count;

	Textures_Material_And_Shader_Booking_Struct() : added_type_count(0) {}

	bool Add_Textures_Material_And_Shader(TextureClass** texs, VertexMaterialClass* mat, ShaderClass shd)
	{
		for (unsigned a=0;a<added_type_count;++a) {
			// Compare textures
			bool all_textures_same = true;
			for (unsigned int stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; stage++) {
				all_textures_same = all_textures_same && (texs[stage] == added_textures[stage][a]);
			}
			if (all_textures_same && Equal_Material(mat,added_materials[a]) && shd==added_shaders[a]) {
				return false;
			}
		}
		WWASSERT(added_type_count<MAX_ADDED_TYPE_COUNT);
		for (unsigned int stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; stage++) {
			added_textures[stage][added_type_count]=texs[stage];
		}
		added_materials[added_type_count]=mat;
		added_shaders[added_type_count]=shd;
		added_type_count++;
		return true;
	}
};

void DX8FVFCategoryContainer::Generate_Texture_Categories(Vertex_Split_Table& split_table,unsigned vertex_offset)
{
	int polygon_count=split_table.Get_Polygon_Count();
	int index_count=polygon_count*3*split_table.Get_Pass_Count(); 

	/*
	** If we don't have an index buffer yet, allocate one.  Make it hold at least 12000 entries,
	** more if the mesh requires it.  
	*/
	if (!index_buffer) {
		int ib_size=12000;  
		if (ib_size<index_count) ib_size=index_count;
		if (sorting) {
			index_buffer=NEW_REF(SortingIndexBufferClass,(ib_size));
		}
		else {
			index_buffer=NEW_REF(RenderIndexBufferClass,(
				ib_size,
				RenderIndexBufferClass::USAGE_DEFAULT));
		}
	}

	for (unsigned pass=0;pass<split_table.Get_Pass_Count();++pass) {
		Textures_Material_And_Shader_Booking_Struct textures_material_and_shader_booking;

		unsigned old_used_indices=used_indices;

		for (int i=0;i<polygon_count;++i) {
			TextureClass* textures[MeshMatDescClass::MAX_TEX_STAGES];
			WWASSERT(MAX_TEXTURE_STAGES==MeshMatDescClass::MAX_TEX_STAGES);
			for (int stage=0;stage<MeshMatDescClass::MAX_TEX_STAGES;stage++) {
				textures[stage]=split_table.Peek_Texture(i,pass,stage);
			}
			VertexMaterialClass* mat=split_table.Peek_Material(i,pass);
			ShaderClass shader=split_table.Peek_Shader(i,pass);
			if (!textures_material_and_shader_booking.Add_Textures_Material_And_Shader(textures,mat,shader)) continue;

			Insert_To_Texture_Category(split_table,textures,mat,shader,pass,vertex_offset);
		}

		int new_inds=used_indices-old_used_indices;
		WWASSERT(new_inds<=polygon_count*3);
	}
}

// ----------------------------------------------------------------------------

DX8SkinFVFCategoryContainer::DX8SkinFVFCategoryContainer(bool sorting)
	:
	DX8FVFCategoryContainer(VERTEX_FORMAT_XYZNUV1,sorting),
	VisibleVertexCount(0),
	VisibleSkinHead(NULL)
{
}

// ----------------------------------------------------------------------------

DX8SkinFVFCategoryContainer::~DX8SkinFVFCategoryContainer()
{
}

// ----------------------------------------------------------------------------

void DX8SkinFVFCategoryContainer::Log(bool only_visible)
{
#ifdef ENABLE_CATEGORY_LOG
	StringClass work(255,true);
	work.Format("DX8SkinFVFCategoryContainer --------------\n");
	WWDEBUG_SAY((work));

	if (index_buffer) {
		work.Format("IB size (used/total): %d/%d\n",used_indices,index_buffer->Get_Index_Count());
		WWDEBUG_SAY((work));
	}
	else {
		WWDEBUG_SAY(("EMPTY IB\n"));
	}

	for (unsigned pass=0;pass<passes;++pass) {
		TextureCategoryListIterator it(&texture_category_list[pass]);
		while (!it.Is_Done()) {
			it.Peek_Obj()->Log(only_visible);
			it.Next();
		}
	}
#endif
}

// ----------------------------------------------------------------------------

void DX8SkinFVFCategoryContainer::Render(void)
{
	SNAPSHOT_SAY(("DX8SkinFVFCategoryContainer::Render()\n"));
	if (!Anything_To_Render()) {
		SNAPSHOT_SAY(("Nothing to render\n"));
		return;
	}
	AnythingToRender=false;

	std::vector<Vector3> deformed_vertices;
	std::vector<Vector3> deformed_normals;

	MeshClass * mesh = VisibleSkinHead;
	while (mesh != NULL) {
		MeshClass * next_visible = mesh->Peek_Next_Visible_Skin();
		mesh->Set_Next_Visible_Skin(NULL);

		MeshModelClass * model = mesh->Peek_Model();
		DX8_RECORD_SKIN_RENDER(mesh->Get_Num_Polys(), model->Get_Vertex_Count());
		if (sorting) {
			const int vertex_count = model->Get_Vertex_Count();
			deformed_vertices.resize(vertex_count);
			deformed_normals.resize(vertex_count);
			mesh->Get_Deformed_Vertices(deformed_vertices.data(), deformed_normals.data());

			DynamicVBAccessClass skin_vertex_buffer(BUFFER_TYPE_DYNAMIC_SORTING, dynamic_vertex_format, static_cast<unsigned short>(vertex_count));
			{
				DynamicVBAccessClass::WriteLockClass lock(&skin_vertex_buffer);
				VertexFormatXYZNDUV2 * vertices = lock.Get_Formatted_Vertex_Array();
				const Vector2 * uv0 = model->Get_UV_Array_By_Index(0);
				const Vector2 * uv1 = model->Get_UV_Array_By_Index(1);
				const unsigned * diffuse = model->Get_Color_Array(0, false);

				for (int index = 0; index < vertex_count; ++index) {
					VertexFormatXYZNDUV2 & vertex = vertices[index];
					const Vector3 & position = deformed_vertices[index];
					const Vector3 & normal = deformed_normals[index];

					vertex.x = position.X;
					vertex.y = position.Y;
					vertex.z = position.Z;
					vertex.nx = normal.X;
					vertex.ny = normal.Y;
					vertex.nz = normal.Z;
					vertex.diffuse = diffuse != NULL ? diffuse[index] : 0;
					vertex.u1 = uv0 != NULL ? uv0[index].X : 0.0f;
					vertex.v1 = uv0 != NULL ? uv0[index].Y : 0.0f;
					vertex.u2 = uv1 != NULL ? uv1[index].X : 0.0f;
					vertex.v2 = uv1 != NULL ? uv1[index].Y : 0.0f;
				}
			}

			mesh->Set_Base_Vertex_Offset(0);
			DX8Wrapper::Set_Vertex_Buffer(skin_vertex_buffer);
			DX8Wrapper::Set_Index_Buffer(index_buffer,0);

			for (unsigned pass = 0; pass < passes; ++pass) {
				TextureCategoryListIterator it(&visible_texture_category_list[pass]);
				while (!it.Is_Done()) {
					it.Peek_Obj()->Render_Mesh(mesh, NULL, index_buffer);
					it.Next();
				}
			}

			Render_Queued_Material_Passes_For_Mesh(mesh, NULL);
		} else {
			RenderVertexBufferClass * skin_vertex_buffer = model->Get_Skin_Vertex_Buffer();
			if (skin_vertex_buffer != NULL && BgfxRenderer::Bind_Skinning_Palette(*mesh)) {
				mesh->Set_Base_Vertex_Offset(0);
				DX8Wrapper::Set_Vertex_Buffer(skin_vertex_buffer);
				DX8Wrapper::Set_Index_Buffer(index_buffer,0);

				for (unsigned pass = 0; pass < passes; ++pass) {
					TextureCategoryListIterator it(&visible_texture_category_list[pass]);
					while (!it.Is_Done()) {
						it.Peek_Obj()->Render_Mesh(mesh, skin_vertex_buffer, index_buffer);
						it.Next();
					}
				}

				Render_Queued_Material_Passes_For_Mesh(mesh, skin_vertex_buffer);
			}
		}

		mesh = next_visible;
	}

	for (unsigned pass=0;pass<passes;++pass) {
		while (visible_texture_category_list[pass].Remove_Head() != NULL) {
		}
	}

	VisibleSkinHead = NULL;
	VisibleVertexCount = 0;
}

bool DX8SkinFVFCategoryContainer::Check_If_Mesh_Fits(MeshModelClass* mmc)
{
	if (!index_buffer) return true;	// No IB created - mesh will fit as a new ib will be created when inserting
	int required_polygons=mmc->Get_Polygon_Count();
	if (mmc->Get_Gap_Filler()) {
		required_polygons+=mmc->Get_Gap_Filler()->Get_Polygon_Count();
	}

	if ((required_polygons*3*mmc->Get_Pass_Count())<=index_buffer->Get_Index_Count()-used_indices) {
		return true;
	}
	return false;
}

void DX8SkinFVFCategoryContainer::Add_Visible_Skin(MeshClass * mesh) 
{
	mesh->Set_Next_Visible_Skin(VisibleSkinHead);
	VisibleSkinHead = mesh;
	VisibleVertexCount += mesh->Peek_Model()->Get_Vertex_Count();
}


// ----------------------------------------------------------------------------

void DX8SkinFVFCategoryContainer::Reset()
{
	VisibleVertexCount = 0;
	VisibleSkinHead = NULL;
	
	for (unsigned pass=0;pass<passes;++pass) {
		while (DX8TextureCategoryClass* texture_category=texture_category_list[pass].Peek_Head()) {
			delete texture_category;
		}
	}

	REF_PTR_RELEASE(index_buffer);
	used_indices=0;
}

// ----------------------------------------------------------------------------

void DX8SkinFVFCategoryContainer::Add_Mesh(MeshClass* mesh)
{
	Vertex_Split_Table split_table(mesh);

	Generate_Texture_Categories(split_table,0);
}

void DX8SkinFVFCategoryContainer::Render_Queued_Material_Passes_For_Mesh(MeshClass * mesh, VertexBufferClass * vertex_buffer)
{
	if (mesh == NULL || visible_matpass_head == NULL) {
		return;
	}

	MatPassTaskClass * matching_head = NULL;
	MatPassTaskClass * matching_tail = NULL;
	MatPassTaskClass * remaining_head = NULL;
	MatPassTaskClass * remaining_tail = NULL;

	while (visible_matpass_head != NULL) {
		MatPassTaskClass * task = visible_matpass_head;
		visible_matpass_head = task->Get_Next_Visible();
		task->Set_Next_Visible(NULL);

		MatPassTaskClass *& target_head = task->Peek_Mesh() == mesh ? matching_head : remaining_head;
		MatPassTaskClass *& target_tail = task->Peek_Mesh() == mesh ? matching_tail : remaining_tail;
		if (target_tail != NULL) {
			target_tail->Set_Next_Visible(task);
		} else {
			target_head = task;
		}
		target_tail = task;
	}

	visible_matpass_head = remaining_head;
	visible_matpass_tail = remaining_tail;
	if (matching_head == NULL) {
		return;
	}

	if (vertex_buffer != NULL) {
		DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
	}
	DX8Wrapper::Set_Index_Buffer(index_buffer,0);
	while (matching_head != NULL) {
		matching_head->Peek_Mesh()->Render_Material_Pass(matching_head->Peek_Material_Pass(), index_buffer);
		MatPassTaskClass * next_task = matching_head->Get_Next_Visible();
		delete matching_head;
		matching_head = next_task;
	}
}

void DX8SkinFVFCategoryContainer::Render_Material_Passes_For_Mesh(MeshClass * mesh,MaterialPassClass * const * passes,int pass_count)
{
	if (mesh == NULL || passes == NULL || pass_count <= 0 || index_buffer == NULL) {
		return;
	}

	MeshModelClass * model = mesh->Peek_Model();
	if (model == NULL) {
		return;
	}

	if (sorting) {
		const int vertex_count = model->Get_Vertex_Count();
		std::vector<Vector3> deformed_vertices(vertex_count);
		std::vector<Vector3> deformed_normals(vertex_count);
		mesh->Get_Deformed_Vertices(deformed_vertices.data(), deformed_normals.data());

		DynamicVBAccessClass skin_vertex_buffer(BUFFER_TYPE_DYNAMIC_SORTING, dynamic_vertex_format, static_cast<unsigned short>(vertex_count));
		{
			DynamicVBAccessClass::WriteLockClass lock(&skin_vertex_buffer);
			VertexFormatXYZNDUV2 * vertices = lock.Get_Formatted_Vertex_Array();
			const Vector2 * uv0 = model->Get_UV_Array_By_Index(0);
			const Vector2 * uv1 = model->Get_UV_Array_By_Index(1);
			const unsigned * diffuse = model->Get_Color_Array(0, false);

			for (int index = 0; index < vertex_count; ++index) {
				VertexFormatXYZNDUV2 & vertex = vertices[index];
				const Vector3 & position = deformed_vertices[index];
				const Vector3 & normal = deformed_normals[index];

				vertex.x = position.X;
				vertex.y = position.Y;
				vertex.z = position.Z;
				vertex.nx = normal.X;
				vertex.ny = normal.Y;
				vertex.nz = normal.Z;
				vertex.diffuse = diffuse != NULL ? diffuse[index] : 0;
				vertex.u1 = uv0 != NULL ? uv0[index].X : 0.0f;
				vertex.v1 = uv0 != NULL ? uv0[index].Y : 0.0f;
				vertex.u2 = uv1 != NULL ? uv1[index].X : 0.0f;
				vertex.v2 = uv1 != NULL ? uv1[index].Y : 0.0f;
			}
		}

		mesh->Set_Base_Vertex_Offset(0);
		DX8Wrapper::Set_Vertex_Buffer(skin_vertex_buffer);
		DX8Wrapper::Set_Index_Buffer(index_buffer,0);
		for (int pass_index = 0; pass_index < pass_count; ++pass_index) {
			MaterialPassClass * pass = passes[pass_index];
			if (pass != NULL) {
				mesh->Render_Material_Pass(pass,index_buffer);
			}
		}
		return;
	}

	RenderVertexBufferClass * skin_vertex_buffer = model->Get_Skin_Vertex_Buffer();
	if (skin_vertex_buffer == NULL || !BgfxRenderer::Bind_Skinning_Palette(*mesh)) {
		return;
	}

	mesh->Set_Base_Vertex_Offset(0);
	DX8Wrapper::Set_Vertex_Buffer(skin_vertex_buffer);
	DX8Wrapper::Set_Index_Buffer(index_buffer,0);
	for (int pass_index = 0; pass_index < pass_count; ++pass_index) {
		MaterialPassClass * pass = passes[pass_index];
		if (pass != NULL) {
			mesh->Render_Material_Pass(pass,index_buffer);
		}
	}
}

// ----------------------------------------------------------------------------

unsigned DX8TextureCategoryClass::Add_Mesh(
	Vertex_Split_Table& split_table,
	unsigned vertex_offset,
	unsigned index_offset,
	IndexBufferClass* index_buffer,
	unsigned pass)
{
	int poly_count=split_table.Get_Polygon_Count();

	unsigned index_count=0;

	/*
	** Count the polygons in the given mesh in the given pass which match this texture category
	*/
	unsigned polygons=0;

	for (int i=0;i<poly_count;++i) {
		bool all_textures_same = true;
		for (unsigned int stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; stage++) {
			all_textures_same = all_textures_same && (split_table.Peek_Texture(i, pass, stage) == textures[stage]);
		}
		VertexMaterialClass* mat=split_table.Peek_Material(i,pass);
		ShaderClass shd=split_table.Peek_Shader(i,pass);

		if (all_textures_same && Equal_Material(mat,material) && shd==shader) {
			polygons++;
		}
	}

	/*
	** Add the indices for the polygons that match into this renderer's dx8 index table.
	*/
	if (polygons) {

		index_count=polygons*3;
#ifndef ENABLE_STRIPING
		bool stripify=false;
#else
		bool stripify=true;
		if (index_buffer->Type()==BUFFER_TYPE_SORTING || index_buffer->Type()==BUFFER_TYPE_DYNAMIC_SORTING) {
			stripify=false;
		}
#endif;
		const TriIndex* src_indices=(const TriIndex*)split_table.Get_Polygon_Array(pass);//mmc->Get_Polygon_Array();

		if (stripify) {
			int* triangles=new int[index_count];
			int triangle_index_count=0;
			for (int i=0;i<poly_count;++i) {
				bool all_textures_same = true;
				for (unsigned int stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; stage++) {
					all_textures_same = all_textures_same && (split_table.Peek_Texture(i, pass, stage) == textures[stage]);
				}
				VertexMaterialClass* mat=split_table.Peek_Material(i,pass);
				ShaderClass shd=split_table.Peek_Shader(i,pass);

				if (all_textures_same && Equal_Material(mat,material) && shd==shader) {
					triangles[triangle_index_count++]=src_indices[i][0]+vertex_offset;
					triangles[triangle_index_count++]=src_indices[i][1]+vertex_offset;
					triangles[triangle_index_count++]=src_indices[i][2]+vertex_offset;
				}
			}

			int* strips=StripOptimizerClass::Stripify(triangles, triangle_index_count/3);
			delete[] triangles;
			int* strip=StripOptimizerClass::Combine_Strips(strips+1,strips[0]);
			delete[] strips;

			if (index_count<unsigned(strip[0])) {
				stripify=false;
			}
			else {
				index_count=strip[0];

				DX8PolygonRendererClass* p_renderer=new DX8PolygonRendererClass(
					index_count,
					split_table.Get_Mesh_Class(),
					this,
					vertex_offset,
					index_offset,
					true);
				PolygonRendererList.Add_Tail(p_renderer);

				{
					IndexBufferClass::AppendLockClass l(index_buffer,index_offset,index_count);
					unsigned short* dst_indices=l.Get_Index_Array();

					unsigned short vmin=0xffff;
					unsigned short vmax=0;

					/*
					** Iterate over the polys for this pass, adding each one that matches this texture+material+shader
					*/
					for (unsigned i=0;i<index_count;++i) {
						unsigned short idx;

						idx=static_cast<unsigned short>(strip[i+1]);
						vmin=MIN(vmin,idx);
						vmax=MAX(vmax,idx);
						*dst_indices++=idx;
					}
					
					/*
					** Remember the min and max vertex indices that these polygons used (for optimization)
					*/
					p_renderer->Set_Vertex_Index_Range(vmin,vmax-vmin+1);
				}
			}
			delete[] strip;
		}

		// Need to check stripify again as it may be changed to false by the previous statement
		if (!stripify ) {
			DX8PolygonRendererClass* p_renderer=new DX8PolygonRendererClass(
				index_count,
				split_table.Get_Mesh_Class(),
				this,
				vertex_offset,
				index_offset,
				false);
			PolygonRendererList.Add_Tail(p_renderer);

			IndexBufferClass::AppendLockClass l(index_buffer,index_offset,index_count);
			unsigned short* dst_indices=l.Get_Index_Array();

			unsigned short vmin=0xffff;
			unsigned short vmax=0;

			/*
			** Iterate over the polys for this pass, adding each one that matches this texture+material+shader
			*/
			for (int i=0;i<poly_count;++i) {
				bool all_textures_same = true;
				for (unsigned int stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; stage++) {
					all_textures_same = all_textures_same && (split_table.Peek_Texture(i, pass, stage) == textures[stage]);
				}
				VertexMaterialClass* mat=split_table.Peek_Material(i,pass);
				ShaderClass shd=split_table.Peek_Shader(i,pass);

				if (all_textures_same && Equal_Material(mat,material) && shd==shader) {
					unsigned short idx;

					idx=static_cast<unsigned short>(src_indices[i][0] + vertex_offset);
					vmin=MIN(vmin,idx);
					vmax=MAX(vmax,idx);
					*dst_indices++=idx;
//					WWDEBUG_SAY(("%d, ",idx));

					idx=static_cast<unsigned short>(src_indices[i][1] + vertex_offset);
					vmin=MIN(vmin,idx);
					vmax=MAX(vmax,idx);
					*dst_indices++=idx;
//					WWDEBUG_SAY(("%d, ",idx));

					idx=static_cast<unsigned short>(src_indices[i][2] + vertex_offset);
					vmin=MIN(vmin,idx);
					vmax=MAX(vmax,idx);
					*dst_indices++=idx;
//					WWDEBUG_SAY(("%d\n",idx));
				}
			}

			WWASSERT((vmax-vmin)<split_table.Get_Mesh_Model_Class()->Get_Vertex_Count());
			
			/*
			** Remember the min and max vertex indices that these polygons used (for optimization)
			*/
			p_renderer->Set_Vertex_Index_Range(vmin,vmax-vmin+1);
			WWASSERT(index_count<=unsigned(split_table.Get_Polygon_Count()*3));
		}
	}

	return index_count;
}

// ----------------------------------------------------------------------------

void DX8TextureCategoryClass::Render(VertexBufferClass *vertex_buffer, IndexBufferClass *index_buffer)
{
	RenderStateStruct active_state;
	VertexBufferClass * active_vertex_buffer = vertex_buffer;
	IndexBufferClass * active_index_buffer = index_buffer;
	unsigned active_vertex_buffer_offset = 0;
	unsigned active_index_buffer_offset = 0;
	if (active_vertex_buffer == NULL || active_index_buffer == NULL) {
		DX8Wrapper::Get_Render_State(active_state);
		if (active_vertex_buffer == NULL) {
			active_vertex_buffer = active_state.vertex_buffer;
			active_vertex_buffer_offset = active_state.vba_offset;
		}
		if (active_index_buffer == NULL) {
			active_index_buffer = active_state.index_buffer;
			active_index_buffer_offset = active_state.iba_offset;
		}
	}

	Matrix4 view_transform(true);
	DX8Wrapper::Get_Transform(D3DTS_VIEW, view_transform);
	Matrix4 projection_transform(true);
	DX8Wrapper::Get_Transform(D3DTS_PROJECTION, projection_transform);
	WW3D::FixedFunctionStateDesc fixed_function_state;
	WW3D::Capture_Current_Fixed_Function_State(fixed_function_state, Peek_Material());
	
	PolyRenderTaskClass * prt = render_task_head;
	while (prt) {

		/*
		** Dig out the parameters for this render task
		*/
		DX8PolygonRendererClass * renderer = prt->Peek_Polygon_Renderer();
		MeshClass * mesh = prt->Peek_Mesh();

		SNAPSHOT_SAY(("mesh = %s\n",mesh->Get_Name()));

		TextureClass *applied_textures[MAX_TEXTURE_STAGES] = {};

		{
			for (unsigned i = 0; i < MAX_TEXTURE_STAGES; ++i) {
				applied_textures[i] = Peek_Texture(i);
			}
		}

		/*
		** Support for ALIGNED and ORIENTED camera modes
		*/
		const Matrix3D* world_transform = &mesh->Get_Transform();
		Matrix3D tmp_world;

		if (mesh->Peek_Model()->Get_Flag(MeshModelClass::ALIGNED)) {
			SNAPSHOT_SAY(("Camera mode ALIGNED\n"));

			Vector3 mesh_position;
			Vector3 camera_z_vector;
			
			TheDX8MeshRenderer.Peek_Camera()->Get_Transform().Get_Z_Vector(&camera_z_vector);
			mesh->Get_Transform().Get_Translation(&mesh_position);

			tmp_world.Obj_Look_At(mesh_position,mesh_position + camera_z_vector,0.0f);
			world_transform = &tmp_world;

		} else if (mesh->Peek_Model()->Get_Flag(MeshModelClass::ORIENTED)) {
			SNAPSHOT_SAY(("Camera mode ORIENTED\n"));
		
			Vector3 mesh_position;
			Vector3 camera_position;

			TheDX8MeshRenderer.Peek_Camera()->Get_Transform().Get_Translation(&camera_position);
			mesh->Get_Transform().Get_Translation(&mesh_position);

			tmp_world.Obj_Look_At(mesh_position,camera_position,0.0f);
			world_transform = &tmp_world;
		
		} else if (mesh->Peek_Model()->Get_Flag(MeshModelClass::SKIN)) {
			SNAPSHOT_SAY(("Set world identity (for skin)\n"));
			
			tmp_world.Make_Identity();
			world_transform = &tmp_world;
		}
		Matrix4 world_matrix(*world_transform);

		// The mesh renderer debugger can disable mesh rendering
		if (!DX8RendererDebugger::Is_Enabled() || !mesh->Is_Disabled_By_Debugger()) {
			/*
			** Render mesh using either sorting or immediate pipeline
			*/
			const PhysClass * shadow_owner = static_cast<const PhysClass *>(mesh->Get_User_Data());
			const bool shadows_suppressed =
				shadow_owner != NULL &&
				shadow_owner->Do_Any_Effects_Suppress_Shadows();
			const bool owner_casts_shadows =
				shadow_owner == NULL ||
				shadow_owner->Is_Shadow_Generation_Enabled();
			const bool receive_shadows =
				Mesh_Pass_Should_Receive_Shadows(*mesh,pass,Get_Shader(),shadows_suppressed);
			const bool cast_shadows =
				pass == 0 &&
				owner_casts_shadows &&
				!shadows_suppressed;
			const bool shadow_only = prt->Is_Shadow_Only() || Mesh_Is_Shadow_Only(*mesh);
			const uint8_t shadow_cascade_mask = cast_shadows ? Get_Mesh_Shadow_Cascade_Mask(*mesh) : 0;
			// ubuntu-touch: the opaque first pass (no blending, depth written) of a mesh marked SORT needs
			// no polygon sort: drawn now with the other opaque geometry it comes out the same. Sorted, it
			// was cut into hundreds of draws wherever its polygons interleave in depth with another
			// sorted mesh's (one distant Nod tank: 280 of a frame's 460 draws). Only the first pass: a
			// later pass is drawn over the ones before it, which may be sorted themselves.
			const ShaderClass pass_shader = Get_Shader();
			const bool opaque_first_pass =
				pass == 0 &&
				pass_shader.Get_Src_Blend_Func() == ShaderClass::SRCBLEND_ONE &&
				pass_shader.Get_Dst_Blend_Func() == ShaderClass::DSTBLEND_ZERO &&
				pass_shader.Get_Depth_Mask() == ShaderClass::DEPTH_WRITE_ENABLE &&
				(pass_shader.Get_Depth_Compare() == ShaderClass::PASS_LEQUAL ||
				 pass_shader.Get_Depth_Compare() == ShaderClass::PASS_LESS);
			if (!shadow_only && !opaque_first_pass && (!!mesh->Peek_Model()->Get_Flag(MeshGeometryClass::SORT)) && WW3D::Is_Sorting_Enabled()) {
				WW3D::FixedFunctionSubmitDesc submission;
				submission.VertexBuffer = active_vertex_buffer;
				submission.VertexBufferOffset = static_cast<unsigned short>(active_vertex_buffer_offset);
				submission.IndexBuffer = active_index_buffer;
				submission.IndexBufferOffset = static_cast<unsigned short>(active_index_buffer_offset);
				submission.IndexBaseOffset = static_cast<unsigned short>(mesh->Get_Base_Vertex_Offset());
				submission.StartIndex = static_cast<unsigned short>(renderer->Get_Index_Offset());
				submission.PolygonCount = static_cast<unsigned short>(renderer->Get_Index_Count() / 3);
				submission.MinVertexIndex = static_cast<unsigned short>(renderer->Get_Min_Vertex_Index());
				submission.VertexCount = static_cast<unsigned short>(renderer->Get_Vertex_Index_Range());
				submission.Textures[0] = applied_textures[0];
				submission.Textures[1] = applied_textures[1];
				submission.Material = Peek_Material();
				submission.Shader = Get_Shader();
				submission.WorldTransform = world_matrix;
				submission.ViewTransform = view_transform;
				submission.ProjectionTransform = projection_transform;
				submission.Lighting = mesh->Get_Lighting_Submission();
				submission.RenderState = &fixed_function_state;
				submission.ReceiveShadows = receive_shadows;
				submission.ShadowCascadeMask = shadow_cascade_mask;
				submission.ShadowOnly = shadow_only;
				SortingRendererClass::Insert_Fixed_Function_Draw(
					mesh->Get_Bounding_Sphere(),
					submission);
			} else {
				WWASSERT(active_vertex_buffer != NULL);
				WWASSERT(active_index_buffer != NULL);
				if (active_vertex_buffer != NULL && active_index_buffer != NULL) {
					(void)classification;

					WW3D::FixedFunctionSubmitDesc submission;
					submission.VertexBuffer = active_vertex_buffer;
					submission.VertexBufferOffset = static_cast<unsigned short>(active_vertex_buffer_offset);
					submission.IndexBuffer = active_index_buffer;
					submission.IndexBufferOffset = static_cast<unsigned short>(active_index_buffer_offset);
					submission.IndexBaseOffset = static_cast<unsigned short>(mesh->Get_Base_Vertex_Offset());
					submission.StartIndex = static_cast<unsigned short>(renderer->Get_Index_Offset());
					submission.PolygonCount = static_cast<unsigned short>(renderer->Is_Strip() ? renderer->Get_Index_Count() - 2 : renderer->Get_Index_Count() / 3);
					submission.MinVertexIndex = static_cast<unsigned short>(renderer->Get_Min_Vertex_Index());
					submission.VertexCount = static_cast<unsigned short>(renderer->Get_Vertex_Index_Range());
					submission.Textures[0] = applied_textures[0];
					submission.Textures[1] = applied_textures[1];
					submission.Material = Peek_Material();
					submission.Shader = Get_Shader();
					submission.WorldTransform = world_matrix;
					submission.ViewTransform = view_transform;
					submission.ProjectionTransform = projection_transform;
					submission.Lighting = mesh->Get_Lighting_Submission();
					submission.RenderState = &fixed_function_state;
					submission.Strip = renderer->Is_Strip();
					submission.ReceiveShadows = receive_shadows;
					submission.ShadowCascadeMask = shadow_cascade_mask;
					submission.ShadowOnly = shadow_only;
					const bool submitted = WW3D::Submit_Fixed_Function_Draw(submission);
					WWASSERT(submitted);
				}
			}
		}

		/*
		** Move to the next render task.  Note that the delete should be fast because prt's are pooled
		*/
		PolyRenderTaskClass * next_prt = prt->Get_Next_Visible();
		delete prt;
		prt = next_prt;
	}

	Clear_Render_List();
}


DX8MeshRendererClass::DX8MeshRendererClass()
	:
	camera(NULL),
	enable_lighting(true),
	texture_category_container_list_skin(NULL),
	visible_decal_meshes(NULL)
{
}

DX8MeshRendererClass::~DX8MeshRendererClass()
{
	Invalidate();
	Clear_Pending_Delete_Lists();
	if (texture_category_container_list_skin != NULL) {
		delete texture_category_container_list_skin;
	}
}

void DX8MeshRendererClass::Init(void)
{
	texture_category_container_list_skin = new FVFCategoryList;
}

void DX8MeshRendererClass::Shutdown(void)
{
	Invalidate();
	Clear_Pending_Delete_Lists();
}

// ----------------------------------------------------------------------------

void DX8MeshRendererClass::Clear_Pending_Delete_Lists()
{
	DynamicVectorClass<DX8TextureCategoryClass *> &texture_delete_list = Get_Texture_Category_Delete_List();
	// These queues are only flushed during renderer teardown. At that point the
	// owning mesh/container graphs are already being invalidated, so queued entries
	// may legitimately point at objects reclaimed elsewhere during shutdown.
	texture_delete_list.Delete_All();

	DynamicVectorClass<DX8FVFCategoryContainer *> &fvf_delete_list = Get_FVF_Category_Container_Delete_List();
	fvf_delete_list.Delete_All();
}

// ----------------------------------------------------------------------------

static void Add_Rigid_Mesh_To_Container(FVFCategoryList* container_list,unsigned fvf,MeshClass* mesh)
{
	WWASSERT(container_list);
	DX8FVFCategoryContainer * container = NULL;
	MeshModelClass * mmc = mesh->Peek_Model();
	bool sorting=((!!mmc->Get_Flag(MeshModelClass::SORT)) && WW3D::Is_Sorting_Enabled() && (mmc->Get_Sort_Level() == SORT_LEVEL_NONE));

	FVFCategoryListIterator it(container_list);
	while (!it.Is_Done()) {
		container = it.Peek_Obj();
		if (sorting==container->Is_Sorting() && container->Check_If_Mesh_Fits(mmc)) {
			container->Add_Mesh(mesh);
			return;
		}
		it.Next();
	}

	container=new DX8RigidFVFCategoryContainer(fvf,sorting);
	container_list->Add_Tail(container);
	container->Add_Mesh(mesh);
}

// ----------------------------------------------------------------------------

bool DX8MeshRendererClass::Is_Modern_Rigid_Opaque_Eligible(const MeshClass * mesh) const
{
	if (mesh == NULL) {
		return false;
	}

	const MeshModelClass * model = mesh->Peek_Model();
	if (model == NULL) {
		return false;
	}

	if (model->Get_Flag(MeshGeometryClass::SKIN) ||
		model->Get_Flag(MeshGeometryClass::SORT))
	{
		return false;
	}

	return !Mesh_Uses_Alpha_Blending(*model);
}

RegisteredRigidMeshClass * DX8MeshRendererClass::Find_Registered_Opaque_Mesh(const MeshClass * mesh) const
{
	if (mesh == NULL) {
		return NULL;
	}

	return _RegisteredOpaqueMeshInstances.Get(const_cast<MeshClass *>(mesh));
}

RegisteredRigidMeshClass * DX8MeshRendererClass::Build_Registered_Opaque_Mesh(MeshClass * mesh)
{
	if (!Is_Modern_Rigid_Opaque_Eligible(mesh)) {
		return NULL;
	}

	RegisteredRigidMeshClass * registration = Find_Registered_Opaque_Mesh(mesh);
	if (registration != NULL) {
		return registration;
	}

	MeshModelClass * model = mesh->Peek_Model();
	unsigned int * user_lighting = mesh->Get_User_Lighting_Array();
	const MeshRegKeyStruct key(model,user_lighting);
	registration = _RegisteredOpaqueMeshTable.Get(key);
	if (registration == NULL) {
		const unsigned fvf = DX8FVFCategoryContainer::Define_FVF(model,user_lighting,enable_lighting);
		Vertex_Split_Table split_table(mesh);
		const int needed_vertices = static_cast<int>(split_table.Get_Vertex_Count());
		const int index_capacity = WWMath::Max(1,split_table.Get_Polygon_Count() * 3 * split_table.Get_Pass_Count());

		registration = new RegisteredRigidMeshClass(key,fvf);
		RenderVertexBufferClass * vertex_buffer = NEW_REF(RenderVertexBufferClass,(
			fvf,
			WWMath::Max(1,needed_vertices),
			RenderVertexBufferClass::USAGE_DEFAULT));
		RenderIndexBufferClass * index_buffer = NEW_REF(RenderIndexBufferClass,(
			index_capacity,
			RenderIndexBufferClass::USAGE_DEFAULT));
		registration->Set_Buffers(vertex_buffer,index_buffer);
		REF_PTR_RELEASE(vertex_buffer);
		REF_PTR_RELEASE(index_buffer);

		VertexBufferClass::AppendLockClass vertex_lock(registration->Get_Vertex_Buffer(),0,split_table.Get_Vertex_Count());
		const VertexFormatInfoClass fi = registration->Get_Vertex_Buffer()->Vertex_Format_Info();
		unsigned char * vb = reinterpret_cast<unsigned char *>(vertex_lock.Get_Vertex_Array());
		const Vector3 * locs = split_table.Get_Vertex_Array();
		const Vector3 * norms = split_table.Get_Vertex_Normal_Array();
		const unsigned * diffuse = split_table.Get_Color_Array(0);
		const unsigned * specular = split_table.Get_Color_Array(1);
		for (unsigned i = 0; i < split_table.Get_Vertex_Count(); ++i) {
			*reinterpret_cast<Vector3 *>(vb + fi.Get_Location_Offset()) = locs[i];

			if ((fvf & D3DFVF_NORMAL) == D3DFVF_NORMAL && norms != NULL) {
				*reinterpret_cast<Vector3 *>(vb + fi.Get_Normal_Offset()) = norms[i];
			}

			if ((fvf & D3DFVF_DIFFUSE) == D3DFVF_DIFFUSE) {
				*reinterpret_cast<unsigned int *>(vb + fi.Get_Diffuse_Offset()) =
					diffuse != NULL ? diffuse[i] : 0xFFFFFFFF;
			}

			if ((fvf & D3DFVF_SPECULAR) == D3DFVF_SPECULAR) {
				*reinterpret_cast<unsigned int *>(vb + fi.Get_Specular_Offset()) =
					specular != NULL ? specular[i] : 0xFFFFFFFF;
			}

			vb += fi.Get_Vertex_Size();
		}

		int uvcount = 0;
		if ((fvf & D3DFVF_TEX1) == D3DFVF_TEX1) uvcount = 1;
		if ((fvf & D3DFVF_TEX2) == D3DFVF_TEX2) uvcount = 2;
		if ((fvf & D3DFVF_TEX3) == D3DFVF_TEX3) uvcount = 3;
		if ((fvf & D3DFVF_TEX4) == D3DFVF_TEX4) uvcount = 4;
		if ((fvf & D3DFVF_TEX5) == D3DFVF_TEX5) uvcount = 5;
		if ((fvf & D3DFVF_TEX6) == D3DFVF_TEX6) uvcount = 6;
		if ((fvf & D3DFVF_TEX7) == D3DFVF_TEX7) uvcount = 7;
		if ((fvf & D3DFVF_TEX8) == D3DFVF_TEX8) uvcount = 8;

		for (int uv_index = 0; uv_index < uvcount; ++uv_index) {
			const Vector2 * uvs = split_table.Get_UV_Array(uv_index);
			if (uvs == NULL) {
				continue;
			}

			unsigned char * uv_vertices = reinterpret_cast<unsigned char *>(vertex_lock.Get_Vertex_Array());
			for (unsigned vertex_index = 0; vertex_index < split_table.Get_Vertex_Count(); ++vertex_index) {
				*reinterpret_cast<Vector2 *>(uv_vertices + fi.Get_Tex_Offset(uv_index)) = uvs[vertex_index];
				uv_vertices += fi.Get_Vertex_Size();
			}
		}

		unsigned used_indices = 0;
		for (unsigned pass = 0; pass < split_table.Get_Pass_Count(); ++pass) {
			Textures_Material_And_Shader_Booking_Struct booking;
			for (int poly_index = 0; poly_index < split_table.Get_Polygon_Count(); ++poly_index) {
				TextureClass * textures[MeshMatDescClass::MAX_TEX_STAGES];
				for (unsigned stage = 0; stage < MeshMatDescClass::MAX_TEX_STAGES; ++stage) {
					textures[stage] = split_table.Peek_Texture(poly_index,pass,stage);
				}

				VertexMaterialClass * material = split_table.Peek_Material(poly_index,pass);
				ShaderClass shader = split_table.Peek_Shader(poly_index,pass);
				if (!booking.Add_Textures_Material_And_Shader(textures,material,shader)) {
					continue;
				}

				used_indices += Add_Registered_Rigid_Draw(
					*registration,
					split_table,
					textures,
					material,
					shader,
					pass,
					used_indices);
			}
		}

		if (registration->Get_Draws().empty()) {
			delete registration;
			return NULL;
		}

		_RegisteredOpaqueMeshTable.Insert(key,registration);
	}

	registration->Add_Ref();
	_RegisteredOpaqueMeshInstances.Insert(mesh,registration);
	mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_REGISTERED_OPAQUE;
	return registration;
}

bool DX8MeshRendererClass::Is_Mesh_Registered(const MeshClass * mesh) const
{
	return mesh != NULL && mesh->Has_Render_Registration();
}

DX8FVFCategoryContainer * DX8MeshRendererClass::Find_Legacy_FVF_Category_Container(const MeshClass * mesh) const
{
	if (mesh == NULL || !mesh->Uses_Legacy_Render_Path()) {
		return NULL;
	}

	const DX8PolygonRendererClass * polygon_renderer = mesh->PolygonRendererList.Peek_Head();
	if (polygon_renderer == NULL) {
		return NULL;
	}

	const DX8TextureCategoryClass * texture_category = polygon_renderer->Get_Texture_Category();
	if (texture_category == NULL) {
		return NULL;
	}

	return const_cast<DX8FVFCategoryContainer *>(texture_category->Get_Container());
}

bool DX8MeshRendererClass::Queue_Base_Passes(MeshClass * mesh,bool shadow_only)
{
	if (mesh == NULL) {
		return false;
	}

	if (mesh->Uses_Registered_Opaque_Render_Path() || Is_Modern_Rigid_Opaque_Eligible(mesh)) {
		if (Queue_Registered_Opaque_Mesh(mesh,shadow_only)) {
			return true;
		}
	}

	bool queued = false;
	DX8PolygonRendererListIterator it(&(mesh->PolygonRendererList));
	while (!it.Is_Done()) {
		DX8PolygonRendererClass * polygon_renderer = it.Peek_Obj();
		if (polygon_renderer != NULL && polygon_renderer->Get_Texture_Category() != NULL) {
			DX8TextureCategoryClass * category = polygon_renderer->Get_Texture_Category();
			if (!shadow_only || category->Get_Pass() == 0) {
				category->Add_Render_Task(polygon_renderer,mesh,shadow_only);
				queued = true;
			}
		}
		it.Next();
	}

	return queued;
}

bool DX8MeshRendererClass::Queue_Material_Pass(MaterialPassClass * pass,MeshClass * mesh,bool delayed)
{
	if (mesh == NULL || pass == NULL) {
		return false;
	}

	if (mesh->Uses_Registered_Opaque_Render_Path() || Is_Modern_Rigid_Opaque_Eligible(mesh)) {
		MaterialPassClass * single_pass = pass;
		return Render_Registered_Material_Passes(mesh,&single_pass,1);
	}

	DX8FVFCategoryContainer * container = Find_Legacy_FVF_Category_Container(mesh);
	if (container == NULL) {
		return false;
	}

	if (delayed) {
		container->Add_Delayed_Visible_Material_Pass(pass,mesh);
	} else {
		container->Add_Visible_Material_Pass(pass,mesh);
	}

	return true;
}

bool DX8MeshRendererClass::Render_Material_Passes(
	MeshClass * mesh,
	MaterialPassClass * const * passes,
	int pass_count)
{
	if (mesh == NULL || passes == NULL || pass_count <= 0) {
		return false;
	}

	if (mesh->Uses_Registered_Opaque_Render_Path() || Is_Modern_Rigid_Opaque_Eligible(mesh)) {
		return Render_Registered_Material_Passes(mesh,passes,pass_count);
	}

	DX8FVFCategoryContainer * container = Find_Legacy_FVF_Category_Container(mesh);
	if (container == NULL) {
		return false;
	}

	container->Render_Material_Passes_For_Mesh(mesh,passes,pass_count);
	return true;
}

bool DX8MeshRendererClass::Queue_Skin(MeshClass * mesh)
{
	if (mesh == NULL || !mesh->Peek_Model()->Get_Flag(MeshGeometryClass::SKIN)) {
		return false;
	}

	DX8FVFCategoryContainer * container = Find_Legacy_FVF_Category_Container(mesh);
	if (container == NULL) {
		return false;
	}

	DX8SkinFVFCategoryContainer * skin_container = static_cast<DX8SkinFVFCategoryContainer *>(container);
	skin_container->Add_Visible_Skin(mesh);
	return true;
}

bool DX8MeshRendererClass::Queue_Registered_Opaque_Mesh(MeshClass * mesh,bool shadow_only)
{
	RegisteredRigidMeshClass * registration = Find_Registered_Opaque_Mesh(mesh);
	if (registration == NULL) {
		registration = Build_Registered_Opaque_Mesh(mesh);
	}
	if (registration == NULL) {
		return false;
	}

	const std::vector<RegisteredRigidMeshDraw> & draws = registration->Get_Draws();
	if (draws.empty()) {
		return false;
	}

	visible_registered_opaque_draws.reserve(visible_registered_opaque_draws.size() + draws.size());
	for (std::vector<RegisteredRigidMeshDraw>::const_iterator it = draws.begin(); it != draws.end(); ++it) {
		if (shadow_only && it->Pass != 0) {
			continue;
		}
		mesh->Add_Ref();
		RegisteredRigidVisibleDrawTask task;
		task.Mesh = mesh;
		task.Registration = registration;
		task.Draw = &(*it);
		task.ShadowOnly = shadow_only;
		visible_registered_opaque_draws.push_back(task);
	}

	return true;
}

// ----------------------------------------------------------------------------

void DX8MeshRendererClass::Unregister_Mesh_Type(MeshClass* mesh)
{
	RegisteredRigidMeshClass * registered_mesh = Find_Registered_Opaque_Mesh(mesh);
	if (registered_mesh != NULL) {
		_RegisteredOpaqueMeshInstances.Remove(mesh,registered_mesh);
		if (registered_mesh->Release_Ref() == 0) {
			delete registered_mesh;
		}

		for (std::vector<RegisteredRigidVisibleDrawTask>::iterator it = visible_registered_opaque_draws.begin();
			it != visible_registered_opaque_draws.end();) {
			if (it->Mesh == mesh) {
				it->Mesh->Release_Ref();
				it = visible_registered_opaque_draws.erase(it);
			} else {
				++it;
			}
		}
	}

	while (DX8PolygonRendererClass* n=mesh->PolygonRendererList.Remove_Head()) {
		delete n;
	}
	_LegacyRegisteredMeshTable.Remove(MeshRegKeyStruct(mesh->Peek_Model(),mesh->Get_User_Lighting_Array()),mesh);
	mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_NONE;

	// Also remove the gap filler!
	MeshModelClass * mmc = mesh->Peek_Model();
	if (mmc->GapFiller) {
		GapFillerClass* gf=mmc->GapFiller;
		mmc->GapFiller=NULL;
		delete gf;
	}
}


void DX8MeshRendererClass::Register_Mesh_Type(MeshClass* mesh)
{
	WWMEMLOG(MEM_GEOMETRY);
	MeshModelClass * mmc = mesh->Peek_Model();
#ifdef ENABLE_CATEGORY_LOG
	WWDEBUG_SAY(("Registering mesh: %s (%d polys, %d verts + %d gap polygons)\n",mmc->Get_Name(),mmc->Get_Polygon_Count(),mmc->Get_Vertex_Count(),mmc->Get_Gap_Filler_Polygon_Count()));
#endif
	bool skin=(mmc->Get_Flag(MeshModelClass::SKIN) && mmc->VertexBoneLink);
	bool sorting=((!!mmc->Get_Flag(MeshModelClass::SORT)) && WW3D::Is_Sorting_Enabled() && (mmc->Get_Sort_Level() == SORT_LEVEL_NONE));

	if (skin) {

		/*
		** This mesh is a skin.  Add it to a DX8SkinFVFCategoryContainer.
		*/
		WWASSERT(texture_category_container_list_skin);

		FVFCategoryListIterator it(texture_category_container_list_skin);
		while (!it.Is_Done()) {
			DX8FVFCategoryContainer * container = it.Peek_Obj();
			if (sorting==container->Is_Sorting() && container->Check_If_Mesh_Fits(mmc)) {
				container->Add_Mesh(mesh);
				mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_LEGACY;
				return;
			}
			it.Next();
		}

		DX8FVFCategoryContainer * new_container=new DX8SkinFVFCategoryContainer(sorting);
		texture_category_container_list_skin->Add_Tail(new_container);
		new_container->Add_Mesh(mesh);
		mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_LEGACY;
	
	} else {
		if (Is_Modern_Rigid_Opaque_Eligible(mesh)) {
			if (Build_Registered_Opaque_Mesh(mesh) != NULL) {
				return;
			}
		}

		unsigned int * user_lighting = mesh->Get_User_Lighting_Array();
		MeshClass * existing_mesh = _LegacyRegisteredMeshTable.Get(MeshRegKeyStruct(mmc,user_lighting));
		if (existing_mesh != NULL) {

			// We found another instance of this mesh model so we can simply clone the poly renderers
			DX8PolygonRendererListIterator it(&(existing_mesh->PolygonRendererList));
			while (!it.Is_Done()) {
				DX8PolygonRendererClass * src_renderer=it.Peek_Obj();
				DX8PolygonRendererClass * new_renderer = new DX8PolygonRendererClass(*src_renderer,mesh);
				src_renderer->Get_Texture_Category()->Add_Polygon_Renderer(new_renderer);
				it.Next();
			}
			mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_LEGACY;

		} else {

			// This mesh model either is not registered yet or has been registered with a 
			// different user lighting array.  Simply add it into the system as if it is a 
			// completely unique mesh.
			unsigned fvf=DX8FVFCategoryContainer::Define_FVF(mmc,user_lighting,enable_lighting);

			/*
			** Search for an existing FVF Category Container that matches this mesh
			*/
			int rigid_list_index = 0;
			for (; rigid_list_index < texture_category_container_lists_rigid.Count(); ++rigid_list_index) {
				FVFCategoryList * list=texture_category_container_lists_rigid[rigid_list_index];
				WWASSERT(list);
				DX8FVFCategoryContainer * container=list->Peek_Head();
				if (container && container->Get_Vertex_Format()!=fvf) continue;

				Add_Rigid_Mesh_To_Container(list,fvf,mesh);
				break;
			}

			if (rigid_list_index == texture_category_container_lists_rigid.Count()) {

				/*
				** We couldn't find an existing FVF category container so we have to add one.  Future
				** meshes that use this FVF will also be able to use this container.
				*/
				FVFCategoryList * new_fvf_category = new FVFCategoryList();
				texture_category_container_lists_rigid.Add(new_fvf_category);
				Add_Rigid_Mesh_To_Container(new_fvf_category,fvf,mesh);
			}

			/*
			** Done processing the mesh, add its polygon renderers to the global registered mesh list
			*/
			if (mesh->PolygonRendererList.Is_Empty() == false) {
				_LegacyRegisteredMeshTable.Insert(MeshRegKeyStruct(mmc,user_lighting),mesh);
				mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_LEGACY;
			}
			else {
				mesh->RenderRegistration = MeshClass::RENDER_REGISTRATION_NONE;
				WWDEBUG_SAY(("Error: Register_Mesh_Type failed! file: %s line: %d\r\n",__FILE__,__LINE__));
			}
		}
	}
	return;
}

static bool Sort_Registered_Visible_Draw_Task(
	const RegisteredRigidVisibleDrawTask & lhs,
	const RegisteredRigidVisibleDrawTask & rhs)
{
	if (lhs.Draw->Pass != rhs.Draw->Pass) {
		return lhs.Draw->Pass < rhs.Draw->Pass;
	}
	if (lhs.Draw->PipelineKey != rhs.Draw->PipelineKey) {
		return lhs.Draw->PipelineKey < rhs.Draw->PipelineKey;
	}
	if (lhs.Draw->TextureKey != rhs.Draw->TextureKey) {
		return lhs.Draw->TextureKey < rhs.Draw->TextureKey;
	}
	if (lhs.Draw->MaterialKey != rhs.Draw->MaterialKey) {
		return lhs.Draw->MaterialKey < rhs.Draw->MaterialKey;
	}
	if (lhs.Registration != rhs.Registration) {
		return lhs.Registration < rhs.Registration;
	}
	return lhs.Draw->StartIndex < rhs.Draw->StartIndex;
}

bool DX8MeshRendererClass::Render_Registered_Material_Passes(
	MeshClass * mesh,
	MaterialPassClass * const * passes,
	int pass_count)
{
	if (mesh == NULL || passes == NULL || pass_count <= 0) {
		return false;
	}

	RegisteredRigidMeshClass * registration = Find_Registered_Opaque_Mesh(mesh);
	if (registration == NULL) {
		registration = Build_Registered_Opaque_Mesh(mesh);
	}
	if (registration == NULL) {
		return false;
	}

	VertexBufferClass * vertex_buffer = registration->Get_Vertex_Buffer();
	IndexBufferClass * index_buffer = registration->Get_Index_Buffer();
	if (vertex_buffer == NULL || index_buffer == NULL) {
		return false;
	}

	const bool has_normals = (registration->Get_Vertex_Format() & VERTEX_FORMAT_FLAG_NORMAL) != 0;
	Matrix4 view_transform(true);
	Matrix4 projection_transform(true);
	DX8Wrapper::Get_Transform(D3DTS_VIEW, view_transform);
	DX8Wrapper::Get_Transform(D3DTS_PROJECTION, projection_transform);
	DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
	mesh->Set_Base_Vertex_Offset(0);

	for (int pass_index = 0; pass_index < pass_count; ++pass_index) {
		MaterialPassClass * pass = passes[pass_index];
		if (pass == NULL) {
			continue;
		}

		TextureClass * pass_textures[MAX_TEXTURE_STAGES] = {};
		Build_Material_Pass_Texture_Array(pass,pass_textures);
		const ShaderClass pass_shader = pass->Peek_Shader();
		const VertexMaterialClass * pass_material = pass->Peek_Material();
		const MaterialClassification classification =
			BgfxRenderer::Classify_Material(pass_shader,pass_material,has_normals);
		const bool receive_shadows = Mesh_Pass_Should_Receive_Shadows(*mesh,pass_index,pass_shader,false);
		const bool shadow_only = Mesh_Is_Shadow_Only(*mesh);
		Matrix4 world_matrix(mesh->Get_Transform());
		WW3D::FixedFunctionStateDesc fixed_function_state;
		WW3D::Capture_Current_Fixed_Function_State(fixed_function_state,pass_material);

		if ((pass->Get_Cull_Volume() != NULL) && MaterialPassClass::Is_Per_Polygon_Culling_Enabled()) {
			SimpleDynVecClass<uint32> clipped_polygons;
			Matrix3D modeltminv;
			mesh->Get_Transform().Get_Orthogonal_Inverse(modeltminv);

			OBBoxClass localbox;
			OBBoxClass::Transform(modeltminv,*(pass->Get_Cull_Volume()),&localbox);

			Vector3 view_dir;
			localbox.Basis.Get_Z_Vector(&view_dir);
			view_dir = -view_dir;

			MeshModelClass * model = mesh->Peek_Model();
			if (model->Has_Cull_Tree()) {
				model->Generate_Rigid_APT(localbox,view_dir,clipped_polygons);
			} else {
				model->Generate_Rigid_APT(view_dir,clipped_polygons);
			}

			if (clipped_polygons.Count() > 0) {
				int min_v = model->Get_Vertex_Count();
				int max_v = 0;
				DynamicIBAccessClass dynamic_ib(BUFFER_TYPE_DYNAMIC_RENDER,clipped_polygons.Count() * 3);
				{
					DynamicIBAccessClass::WriteLockClass lock(&dynamic_ib);
					unsigned short * indices = lock.Get_Index_Array();
					const TriIndex * polys = model->Get_Polygon_Array();
					for (int poly = 0; poly < clipped_polygons.Count(); ++poly) {
						unsigned v0 = polys[clipped_polygons[poly]].I;
						unsigned v1 = polys[clipped_polygons[poly]].J;
						unsigned v2 = polys[clipped_polygons[poly]].K;

					indices[poly * 3 + 0] = static_cast<unsigned short>(v0);
					indices[poly * 3 + 1] = static_cast<unsigned short>(v1);
					indices[poly * 3 + 2] = static_cast<unsigned short>(v2);

					min_v = WWMath::Min(static_cast<int>(v0),min_v);
					min_v = WWMath::Min(static_cast<int>(v1),min_v);
					min_v = WWMath::Min(static_cast<int>(v2),min_v);
					max_v = WWMath::Max(static_cast<int>(v0),max_v);
					max_v = WWMath::Max(static_cast<int>(v1),max_v);
					max_v = WWMath::Max(static_cast<int>(v2),max_v);
				}
			}

			DX8Wrapper::Set_Index_Buffer(dynamic_ib,0);
			RenderStateStruct active_state;
			DX8Wrapper::Get_Render_State(active_state);

			if (active_state.index_buffer != NULL) {
				const bool submitted = Submit_Registered_Fixed_Function_Draw(
					*vertex_buffer,
					0,
					*active_state.index_buffer,
					active_state.iba_offset,
					active_state.index_base_offset,
					0,
					static_cast<unsigned short>(clipped_polygons.Count()),
					static_cast<unsigned short>(min_v),
					static_cast<unsigned short>(max_v - min_v + 1),
					false,
					pass_textures,
					pass_material,
					pass_shader,
					classification,
					receive_shadows,
					false,
					shadow_only,
					world_matrix,
					view_transform,
					projection_transform,
					mesh->Get_Lighting_Submission(),
					&fixed_function_state);
				WWASSERT(submitted);
			}
			}

			continue;
		}

		DX8Wrapper::Set_Index_Buffer(index_buffer,0);
		for (std::vector<RegisteredRigidMeshDraw>::const_iterator it = registration->Get_Draws().begin();
			it != registration->Get_Draws().end();
			++it) {
			const bool submitted = Submit_Registered_Fixed_Function_Draw(
				*vertex_buffer,
				0,
				*index_buffer,
				0,
				0,
				it->StartIndex,
				it->PolygonCount,
				it->MinVertexIndex,
				it->VertexCount,
				it->Strip,
				pass_textures,
				pass_material,
				pass_shader,
				classification,
				receive_shadows,
				false,
				shadow_only,
				world_matrix,
				view_transform,
				projection_transform,
				mesh->Get_Lighting_Submission(),
				&fixed_function_state);
			WWASSERT(submitted);
		}
	}

	return true;
}

void DX8MeshRendererClass::Render_Registered_Opaque_Meshes(void)
{
	if (visible_registered_opaque_draws.empty()) {
		return;
	}

	std::sort(
		visible_registered_opaque_draws.begin(),
		visible_registered_opaque_draws.end(),
		Sort_Registered_Visible_Draw_Task);

	Matrix4 view_transform(true);
	Matrix4 projection_transform(true);
	DX8Wrapper::Get_Transform(D3DTS_VIEW, view_transform);
	DX8Wrapper::Get_Transform(D3DTS_PROJECTION, projection_transform);

	RegisteredRigidMeshClass * active_registration = NULL;
	unsigned current_pass = static_cast<unsigned>(-1);
	DX8Wrapper::Set_DX8_ZBias(0);
	for (std::vector<RegisteredRigidVisibleDrawTask>::const_iterator it = visible_registered_opaque_draws.begin();
		it != visible_registered_opaque_draws.end();
		++it) {
		MeshClass * mesh = it->Mesh;
		RegisteredRigidMeshClass * registration = it->Registration;
		const RegisteredRigidMeshDraw & draw = *it->Draw;
		if (mesh == NULL || registration == NULL) {
			continue;
		}

		if (DX8RendererDebugger::Is_Enabled() && mesh->Is_Disabled_By_Debugger()) {
			continue;
		}

		VertexBufferClass * vertex_buffer = registration->Get_Vertex_Buffer();
		IndexBufferClass * index_buffer = registration->Get_Index_Buffer();
		if (vertex_buffer == NULL || index_buffer == NULL) {
			continue;
		}

		if (active_registration != registration) {
			DX8Wrapper::Set_Vertex_Buffer(vertex_buffer);
			DX8Wrapper::Set_Index_Buffer(index_buffer,0);
			active_registration = registration;
		}

		if (draw.Pass != current_pass) {
			current_pass = draw.Pass;
			DX8Wrapper::Set_DX8_ZBias(current_pass > 15u ? 15 : static_cast<int>(current_pass));
			DX8Wrapper::Get_Transform(D3DTS_PROJECTION, projection_transform);
		}

		TextureClass * applied_textures[MAX_TEXTURE_STAGES] = {};
		Resolve_Registered_Draw_Textures(draw,*mesh,applied_textures);

		Matrix3D tmp_world;
		const Matrix3D * world_transform = Get_Registered_Draw_World_Transform(*mesh,*Peek_Camera(),tmp_world);
		Matrix4 world_matrix(*world_transform);

		const PhysClass * shadow_owner = static_cast<const PhysClass *>(mesh->Get_User_Data());
		const bool shadows_suppressed =
			shadow_owner != NULL &&
			shadow_owner->Do_Any_Effects_Suppress_Shadows();
		const bool owner_casts_shadows =
			shadow_owner == NULL ||
			shadow_owner->Is_Shadow_Generation_Enabled();
		const bool receive_shadows =
			Mesh_Pass_Should_Receive_Shadows(*mesh,draw.Pass,draw.Shader,shadows_suppressed);
		const bool cast_shadows =
			draw.Pass == 0 &&
			owner_casts_shadows &&
			!shadows_suppressed;
		const uint8_t shadow_cascade_mask = cast_shadows ? Get_Mesh_Shadow_Cascade_Mask(*mesh) : 0;
		const bool shadow_only = it->ShadowOnly || Mesh_Is_Shadow_Only(*mesh);

		WW3D::FixedFunctionStateDesc fixed_function_state;
		WW3D::Capture_Current_Fixed_Function_State(fixed_function_state,draw.Material);
		const bool submitted = Submit_Registered_Fixed_Function_Draw(
			*vertex_buffer,
			0,
			*index_buffer,
			0,
			0,
			draw.StartIndex,
			draw.PolygonCount,
			draw.MinVertexIndex,
			draw.VertexCount,
			draw.Strip,
			applied_textures,
			draw.Material,
			draw.Shader,
			draw.Classification,
			receive_shadows,
			shadow_cascade_mask,
			shadow_only,
			world_matrix,
			view_transform,
			projection_transform,
			mesh->Get_Lighting_Submission(),
			&fixed_function_state);
		WWASSERT(submitted);
	}

	for (std::vector<RegisteredRigidVisibleDrawTask>::iterator it = visible_registered_opaque_draws.begin();
		it != visible_registered_opaque_draws.end();
		++it) {
		if (it->Mesh != NULL) {
			it->Mesh->Release_Ref();
		}
	}
	visible_registered_opaque_draws.clear();
	DX8Wrapper::Set_DX8_ZBias(0);
}

static unsigned statistics_requested=0;

void DX8MeshRendererClass::Request_Log_Statistics()
{
	statistics_requested=WW3D::Get_Frame_Count();
}


// ---------------------------------------------------------------------------
//
// Render all meshes that are added to visible lists
//
// ---------------------------------------------------------------------------

static void Render_FVF_Category_Container_List(FVFCategoryList& list)
{
	FVFCategoryListIterator it(&list);
	while (!it.Is_Done()) {
		it.Peek_Obj()->Render();
		it.Next();
	}
}

static void Render_FVF_Category_Container_List_Delayed_Passes(FVFCategoryList& list)
{
	FVFCategoryListIterator it(&list);
	while (!it.Is_Done()) {
		it.Peek_Obj()->Render_Delayed_Procedural_Material_Passes();
		it.Next();
	}
}

void DX8MeshRendererClass::Flush(void)
{
	int i;

	WWPROFILE("DX8MeshRenderer::Flush");
	if (!camera) {
		for (std::vector<RegisteredRigidVisibleDrawTask>::iterator it = visible_registered_opaque_draws.begin();
			it != visible_registered_opaque_draws.end();
			++it) {
			if (it->Mesh != NULL) {
				it->Mesh->Release_Ref();
			}
		}
		visible_registered_opaque_draws.clear();
		return;
	}
	Log_Statistics_String(true);	

	/*
	** Render the FVF categories.  Note that it is critical that skins be 
	** rendered *after* the rigid meshes.  This is caused by the fact that an object may
	** have its base passes disabled and a translucent procedural material pass rendered
	** instead.  In this case, technically we have to delay rendering of the material pass but
	** for skins we just render these passes as we go because we can assume that the
	** bulk of the meshes have already been drawn (there would be extra overhead involved
	** in solving this for skins)
	*/
	Render_Registered_Opaque_Meshes();

	for (i=0;i<texture_category_container_lists_rigid.Count();++i) {
		Render_FVF_Category_Container_List(*texture_category_container_lists_rigid[i]);
	}

	Render_FVF_Category_Container_List(*texture_category_container_list_skin);

	Render_Decal_Meshes();

	/*
	** Render the translucent procedural material passes that were applied to meshes that
	** had their base passes disabled. 
	*/
	for (i=0;i<texture_category_container_lists_rigid.Count();++i) {
		Render_FVF_Category_Container_List_Delayed_Passes(*texture_category_container_lists_rigid[i]);
	}

	DX8Wrapper::Set_Vertex_Buffer(NULL);
	DX8Wrapper::Set_Index_Buffer(NULL,0);
}


void DX8MeshRendererClass::Add_To_Render_List(DecalMeshClass * decalmesh)
{
	WWASSERT(decalmesh != NULL);
	decalmesh->Set_Next_Visible(visible_decal_meshes);
	visible_decal_meshes = decalmesh;
}

void DX8MeshRendererClass::Render_Decal_Meshes(void)
{
	DX8Wrapper::Set_DX8_Render_State(D3DRS_ZBIAS,8);
	
	DecalMeshClass * decal_mesh = visible_decal_meshes;
	while (decal_mesh != NULL) {
		decal_mesh->Render();
		decal_mesh = decal_mesh->Peek_Next_Visible();
	}
	visible_decal_meshes = NULL;

	DX8Wrapper::Set_DX8_Render_State(D3DRS_ZBIAS,0);
}

// ----------------------------------------------------------------------------

static void Log_Container_List(FVFCategoryList& container_list,bool only_visible)
{
	FVFCategoryListIterator it(&container_list);
	while (!it.Is_Done()) {
		it.Peek_Obj()->Log(only_visible);
		it.Next();
	}
}

void DX8MeshRendererClass::Log_Statistics_String(bool only_visible)
{
	if (statistics_requested!=WW3D::Get_Frame_Count()) return;

	for (int i=0;i<texture_category_container_lists_rigid.Count();++i) {
		Log_Container_List(*texture_category_container_lists_rigid[i],only_visible);
	}
	Log_Container_List(*texture_category_container_list_skin,only_visible);

}

static void Invalidate_FVF_Category_Container_List(FVFCategoryList& list)
{
	while (DX8FVFCategoryContainer* fvf_category=list.Remove_Head()) {
		delete fvf_category;
	}
}

void DX8MeshRendererClass::Invalidate()
{
	WWMEMLOG(MEM_RENDERER);
	for (std::vector<RegisteredRigidVisibleDrawTask>::iterator it = visible_registered_opaque_draws.begin();
		it != visible_registered_opaque_draws.end();
		++it) {
		if (it->Mesh != NULL) {
			it->Mesh->Release_Ref();
		}
	}
	visible_registered_opaque_draws.clear();

	HashTemplateIterator<MeshRegKeyStruct,RegisteredRigidMeshClass*> registered_meshes(_RegisteredOpaqueMeshTable);
	while (!registered_meshes.Is_Done()) {
		RegisteredRigidMeshClass * registration = registered_meshes.Peek_Value();
		if (registration != NULL) {
			delete registration;
		}
		registered_meshes.Next();
	}

	_RegisteredOpaqueMeshInstances.Remove_All();
	_RegisteredOpaqueMeshTable.Remove_All();
	_LegacyRegisteredMeshTable.Remove_All();

	for (int i=0;i<texture_category_container_lists_rigid.Count();++i) {
		Invalidate_FVF_Category_Container_List(*texture_category_container_lists_rigid[i]);
		delete texture_category_container_lists_rigid[i];
	}
	if (texture_category_container_list_skin) {
		Invalidate_FVF_Category_Container_List(*texture_category_container_list_skin);
		delete texture_category_container_list_skin;
		texture_category_container_list_skin=NULL;
	}
	texture_category_container_list_skin = new FVFCategoryList;

	texture_category_container_lists_rigid.Delete_All();
}
