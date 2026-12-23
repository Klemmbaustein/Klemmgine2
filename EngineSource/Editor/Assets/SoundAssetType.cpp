#include "SoundAssetType.h"
#include <Engine/Sound/Sound.h>
#include <Engine/Scene.h>
#include <Engine/Objects/SoundObject.h>

using namespace engine;

void engine::editor::SoundAssetType::ReloadAsset(AssetRef Asset)
{
	// TODO: Implement
}

void engine::editor::SoundAssetType::Open(EditorUI* With, AssetRef Asset)
{
}

std::vector<string> engine::editor::SoundAssetType::GetExtensions() const
{
	return { "wav" };
}

SceneObject* engine::editor::SoundAssetType::SpawnInScene(Vector3 Position, AssetRef Asset, Scene* InScene)
{
	auto obj = InScene->CreateObject<SoundObject>(Position);
	obj->Name = Asset.DisplayName();
	obj->LoadFile(Asset);
	return obj;
}
