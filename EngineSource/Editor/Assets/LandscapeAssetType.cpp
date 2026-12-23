#include "LandscapeAssetType.h"
#include <Engine/Objects/LandscapeObject.h>
#include <Engine/Scene.h>

using namespace engine;

void engine::editor::LandscapeAssetType::ReloadAsset(AssetRef Asset)
{
}

void engine::editor::LandscapeAssetType::Open(EditorUI* With, AssetRef Asset)
{
}

std::vector<string> engine::editor::LandscapeAssetType::GetExtensions() const
{
	return { "hmp" };
}

SceneObject* engine::editor::LandscapeAssetType::SpawnInScene(Vector3 Position, AssetRef Asset, Scene* InScene)
{
	auto obj = InScene->CreateObject<LandscapeObject>(Position);
	obj->HeightMap = Asset;
	obj->HeightMap.OnChanged();
	return obj;
}
