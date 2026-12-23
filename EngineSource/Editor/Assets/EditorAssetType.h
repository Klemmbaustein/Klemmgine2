#pragma once
#include <Core/Types.h>
#include <Core/Vector.h>
#include <Engine/File/AssetRef.h>

namespace engine
{
	class SceneObject;
	class Scene;
}

namespace engine::editor
{
	class EditorUI;

	class EditorAssetType
	{
	public:
		virtual ~EditorAssetType() = default;

		virtual void ReloadAsset(AssetRef Asset) = 0;
		virtual void Open(EditorUI* With, AssetRef Asset) = 0;

		virtual SceneObject* SpawnInScene(Vector3 Position, AssetRef Asset, Scene* InScene)
		{
			return nullptr;
		}

		virtual std::vector<string> GetExtensions() const = 0;
	};
}