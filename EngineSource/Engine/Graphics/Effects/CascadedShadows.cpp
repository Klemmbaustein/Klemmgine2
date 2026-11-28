#include "CascadedShadows.h"
#include <Core/Log.h>
#include <Core/StringUtil.h>
#include <Engine/File/Resource.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/vec4.hpp>
#include <Engine/Graphics/Scene/GraphicsScene.h>
using namespace engine;
using namespace engine::graphics;

uint32 CascadedShadows::ShadowResolution = 2048;
static uint32 LastShadowResolution = 1000;
constexpr float CAMERA_FAR_PLANE = 200.0f;
std::vector<float> ShadowCascadeLevels = { CAMERA_FAR_PLANE / 30.0f, CAMERA_FAR_PLANE / 8.0f, CAMERA_FAR_PLANE / 2.0f };

RendererDrawTarget* CascadedShadows::ShadowBuffer = nullptr;
graphics::ShaderObject* CascadedShadows::ShadowShader = nullptr;
graphics::ShaderObject* CascadedShadows::InstancedShadowShader = nullptr;
DrawUniformBuffer* CascadedShadows::ShadowMatrices = nullptr;

CascadedShadows::CascadedShadows()
{
	Enabled = true;
}

void CascadedShadows::Init(Renderer* Render)
{
	Supported = Render->SupportsUniformBuffer();
	if (!Enabled || !Supported)
		return;

	if (ShadowShader)
		return;

	ShadowShader = new ShaderObject(
		resource::GetTextFile("res:shader/internal/shadow.vert"),
		resource::GetTextFile("res:shader/internal/shadow.frag"),
		resource::GetTextFile("res:shader/internal/shadow.geom"),
		{ false },
		Render
	);

	InstancedShadowShader = new ShaderObject(
		resource::GetTextFile("res:shader/internal/shadow.vert"),
		resource::GetTextFile("res:shader/internal/shadow.frag"),
		resource::GetTextFile("res:shader/internal/shadow.geom"),
		{ true },
		Render
	);

	LoadShadowMapBuffer(Render);

	ShadowMatrices = Render->CreateUniformBuffer(sizeof(glm::mat4) * 16);
	ShadowShader->Bind();
	ShadowShader->SetInt(ShadowShader->GetUniformLocation("u_shadowCascadeCount"), int32(ShadowCascadeLevels.size()));
}

void engine::graphics::CascadedShadows::LoadShadowMapBuffer(Renderer* Render)
{
	if (ShadowBuffer)
	{
		delete ShadowBuffer;
	}

	ShadowBuffer = Render->CreateShadowMaps(ShadowResolution, ShadowResolution, ShadowCascadeLevels.size());
	LastShadowResolution = ShadowResolution;
}

void engine::graphics::CascadedShadows::Update(Camera* From)
{
	LastShaders.clear();
	EnvironmentHasShadows = From->UsedEnvironment->Render.SunShadows;
	this->LightDirection = Vector3::Forward(From->UsedEnvironment->SunRotation.EulerVector());
	if (!ShouldRender())
		return;
	auto NewMatrices = GetLightSpaceMatrices(From);

	Matrices.resize(NewMatrices.size());
	CascadeBounds.resize(NewMatrices.size());
	for (size_t i = 0; i < NewMatrices.size(); i++)
	{
		Matrices[i] = NewMatrices[i].Matrix;
		CascadeBounds[i] = NewMatrices[i].Bounds;
	}

	for (size_t i = 0; i < Matrices.size(); ++i)
	{
		ShadowMatrices->Write(i * sizeof(glm::mat4), &Matrices[i], sizeof(glm::mat4));
	}

	BiasModifier = Vector3::Dot(From->GetForward(), LightDirection);
}

void CascadedShadows::Draw(GraphicsScene* With)
{
	if (!ShouldRender())
	{
		if (ShadowBuffer)
		{
			delete ShadowBuffer;
			ShadowBuffer = nullptr;
			LastShadowResolution = 0;
		}

		return;
	}


	if (LastShadowResolution != ShadowResolution)
	{
		LoadShadowMapBuffer(With->Render);
	}

	ShadowBuffer->Activate();
	ShadowBuffer->Clear(false, true, 0);
	std::lock_guard g{ *With->HierarchyMutex };

	std::vector<GraphicsScene::DrawableData> Components = With->NewDrawables;
	if (With->DrawableHierarchy)
	{
		With->DrawableHierarchy->QueryBoxes(this->CascadeBounds, Components);
	}

	for (GraphicsScene::DrawableData& i : Components)
	{
		if (With->RemovedDrawableIds.contains(i.Id))
		{
			continue;
		}

		if (i.Component->CastShadow)
			i.Component->SimpleDraw(With->Render,
				i.Component->InstancedShadows ? InstancedShadowShader : ShadowShader);
	}
}

void engine::graphics::CascadedShadows::BindUniforms(DrawCommand* Pass, ShaderObject* Target) const
{
	if (!Target)
		return;

	if (LastShaders.contains(Target))
	{
		LastShaders.insert(Target);
	}

	Target->SetVec3(Target->GetUniformLocation("u_lightDirection"), LightDirection);

	if (Target->Unlit)
	{
		return;
	}

	if (!ShouldRender())
	{
		Target->SetInt(Target->GetUniformLocation("u_drawShadows"), 0);
		Pass->BindTexture("u_shadowMaps", nullptr);
		return;
	}
	Target->SetInt(Target->GetUniformLocation("u_drawShadows"), 1);

	static const char* Distances[] = {
		"cascadePlaneDistances[0]",
		"cascadePlaneDistances[1]",
		"cascadePlaneDistances[2]",
	};

	for (size_t i = 0; i < ShadowCascadeLevels.size(); ++i)
	{
		Target->SetFloat(Target->GetUniformLocation(Distances[i]),
			ShadowCascadeLevels[i]);
	}

	Pass->BindUniformBlock("LightSpaceMatrices", ShadowMatrices);
	Pass->BindTexture("u_shadowMaps", ShadowBuffer->GetTexture(0));
	Target->SetFloat(Target->GetUniformLocation("u_shadowBiasModifier"), BiasModifier);
	Target->SetInt(Target->GetUniformLocation("u_shadowCascadeCount"), int32(ShadowCascadeLevels.size()));
}

void engine::graphics::CascadedShadows::UnloadShadows()
{
	if (ShadowShader)
	{
		delete ShadowShader;
		ShadowShader = nullptr;
	}

	if (ShadowMatrices)
	{
		delete ShadowMatrices;
		ShadowMatrices = nullptr;
	}

	if (ShadowBuffer)
	{
		delete ShadowBuffer;
		ShadowBuffer = nullptr;
	}
}

CascadedShadows::MatrixEntry CascadedShadows::GetLightSpaceMatrix(graphics::Camera* From, float NearPlane, float FarPlane)
{
	glm::mat4 CameraProjection = glm::perspective(From->FOV, From->Aspect, NearPlane, FarPlane);
	auto Corners = GetFrustumCornersWorldSpace(CameraProjection * From->View);

	glm::vec3 FrustumCenter = glm::vec3(0, 0, 0);
	for (const auto& v : Corners)
	{
		FrustumCenter += glm::vec3(v);
	}
	FrustumCenter /= float(Corners.size());
	const float SnapSize = 5.0f * (FarPlane / CAMERA_FAR_PLANE);

	FrustumCenter.x = std::round(FrustumCenter.x / SnapSize) * SnapSize;
	FrustumCenter.y = std::round(FrustumCenter.y / SnapSize) * SnapSize;
	FrustumCenter.z = std::round(FrustumCenter.z / SnapSize) * SnapSize;

	const auto LightView = glm::lookAt(
		FrustumCenter + glm::vec3(LightDirection.X, LightDirection.Y, LightDirection.Z),
		FrustumCenter,
		glm::vec3(0.0f, 1.0f, 0.0f)
	);

	constexpr float FloatMin = std::numeric_limits<float>::lowest();
	constexpr float FloatMax = std::numeric_limits<float>::max();

	float MinX = FloatMax;
	float MaxX = FloatMin;
	float MinY = FloatMax;
	float MaxY = FloatMin;
	float MinZ = FloatMax;
	float MaxZ = FloatMin;

	for (const auto& v : Corners)
	{
		const auto trf = LightView * v;
		MinX = std::min(MinX, trf.x);
		MaxX = std::max(MaxX, trf.x);
		MinY = std::min(MinY, trf.y);
		MaxY = std::max(MaxY, trf.y);
		MinZ = std::min(MinZ, trf.z);
		MaxZ = std::max(MaxZ, trf.z);
	}

	MinX = std::floor(MinX / SnapSize) * SnapSize - 0.5f;
	MinY = std::floor(MinY / SnapSize) * SnapSize - 0.5f;
	MinZ = std::floor(MinZ / SnapSize) * SnapSize - 0.5f;
	MaxX = std::ceil(MaxX / SnapSize) * SnapSize + 0.5f;
	MaxY = std::ceil(MaxY / SnapSize) * SnapSize + 0.5f;
	MaxZ = std::ceil(MaxZ / SnapSize) * SnapSize + 0.5f;

	constexpr float DepthMultiplier = 10;
	if (MinZ < 0)
	{
		MinZ *= DepthMultiplier;
	}
	else
	{
		MinZ /= DepthMultiplier;
	}
	if (MaxZ < 0)
	{
		MaxZ /= DepthMultiplier;
	}
	else
	{
		MaxZ *= DepthMultiplier;
	}

	const glm::mat4 LightProjection = glm::ortho(MinX, MaxX, MinY, MaxY, MinZ, MaxZ);

	auto Result = LightProjection * LightView;

	auto NewCorners = GetFrustumCornersWorldSpace(Result);
	Vector3 BoundsMin = INFINITY;
	Vector3 BoundsMax = -INFINITY;
	for (const auto& v : NewCorners)
	{
		BoundsMin = BoundsMin.Min(Vector3(v.x, v.y, v.z));
		BoundsMax = BoundsMax.Max(Vector3(v.x, v.y, v.z));
		FrustumCenter += glm::vec3(v);
	}

	return { Result, BoundingBox::FromMinMax(BoundsMin, BoundsMax) };
}

std::vector<CascadedShadows::MatrixEntry> CascadedShadows::GetLightSpaceMatrices(graphics::Camera* From)
{
	const float CameraNearPlane = 0.01f;

	std::vector<MatrixEntry> ret;
	for (size_t i = 0; i < ShadowCascadeLevels.size(); ++i)
	{
		if (i == 0)
		{
			ret.push_back(GetLightSpaceMatrix(From, CameraNearPlane, ShadowCascadeLevels[i]));
		}
		else if (i < ShadowCascadeLevels.size())
		{
			ret.push_back(GetLightSpaceMatrix(From, ShadowCascadeLevels[i - 1], ShadowCascadeLevels[i]));
		}
	}
	return ret;
}

std::vector<glm::vec4> CascadedShadows::GetFrustumCornersWorldSpace(glm::mat4 ViewProjection)
{
	const glm::mat4 InverseViewProjection = glm::inverse(ViewProjection);

	std::vector<glm::vec4> FrustumCorners;
	FrustumCorners.reserve(2 * 2 * 2);
	for (unsigned int x = 0; x < 2; ++x)
	{
		for (unsigned int y = 0; y < 2; ++y)
		{
			for (unsigned int z = 0; z < 2; ++z)
			{
				const glm::vec4 pt = InverseViewProjection * glm::vec4(
					2.0f * x - 1.0f,
					2.0f * y - 1.0f,
					2.0f * z - 1.0f,
					1.0f
				);
				FrustumCorners.push_back(pt / pt.w);
			}
		}
	}
	return FrustumCorners;
}
