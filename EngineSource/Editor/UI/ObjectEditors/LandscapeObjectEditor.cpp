#include "LandscapeObjectEditor.h"
#include <Engine/Objects/LandscapeObject.h>
#include <kui/UI/UIBackground.h>
#include <Editor/UI/EditorUI.h>
#include <Common.kui.hpp>
#include <Core/Log.h>
#include <Editor/UI/Elements/PropertyMenu.h>
#include <Editor/UI/Panels/Viewport.h>
#include <Engine/Stats.h>
#include <Engine/Input.h>

using namespace kui;

kui::UIBox* engine::editor::LandscapeObjectEditor::ShowContextUI(Viewport* ToView, SceneObject* Object)
{
	UIBox* ResultBox = new UIBox(false);
	ResultBox->SetMinWidth(UISize::Parent(1));

	Mode = LandscapeEditMode::Select;

	std::map<LandscapeEditMode, string> Modes = {
		{ LandscapeEditMode::Select, "Select" },
		{ LandscapeEditMode::Shape, "Shape" },
		{ LandscapeEditMode::Flatten, "Flatten" },
		{ LandscapeEditMode::Smooth, "Smooth" },
	};

	auto SelectButton = [](UIButton* btn) {
		btn->SetColor(EditorUI::Theme.HighlightDark);
		btn->SetHoveredColor(EditorUI::Theme.HighlightDark);
		btn->SetPressedColor(EditorUI::Theme.HighlightDark);
		btn->SetBorder(1_px, EditorUI::Theme.Highlight1);
	};

	auto UnSelectButton = [](UIButton* btn) {
		btn->SetColor(EditorUI::Theme.Background);
		btn->SetHoveredColor(EditorUI::Theme.Background * 0.75f);
		btn->SetKeyboardHoveredColor(EditorUI::Theme.Background * 0.75f);
		btn->SetPressedColor(EditorUI::Theme.Background * 0.5f);
		btn->SetBorder(1_px, EditorUI::Theme.Highlight1);
	};

	this->Edited = static_cast<LandscapeObject*>(Object);

	ModeButtons.clear();
	for (auto& i : Modes)
	{
		UIButton* NewButton = new UIButton(true, 0, EditorUI::Theme.Background, nullptr);

		NewButton->OnClicked = [this, Modes, SelectButton, UnSelectButton, NewButton, NewMode = i.first] {
			this->Mode = NewMode;
			for (auto& i : ModeButtons)
			{
				if (i != NewButton)
				{
					UnSelectButton(i);
				}
			}
			SelectButton(NewButton);
		};

		if (i.first == this->Mode)
		{
			SelectButton(NewButton);
		}
		else
		{
			UnSelectButton(NewButton);
		}

		NewButton
			->SetCorner(EditorUI::Theme.CornerSize)
			->SetMinWidth(UISize::Parent(1))
			->SetPadding(5_px)
			->SetHorizontalAlign(UIBox::Align::Centered)
			->AddChild((new UIText(12_px, EditorUI::Theme.Text, i.second, EditorUI::EditorFont))
				->SetPadding(3_px));

		ModeButtons.push_back(NewButton);
		ResultBox->AddChild(NewButton);
	}

	PropertyMenu* Properties = new PropertyMenu();
	Properties->SetMinWidth(150_px);
	Properties->SetMaxWidth(150_px);
	ResultBox->AddChild(Properties);

	Properties->AddFloatEntry("Brush size", BrushSize, nullptr);
	Properties->AddFloatEntry("Intensity", Intensity, nullptr);

	return ResultBox;
}

bool engine::editor::LandscapeObjectEditor::HandleMouseClick(Viewport* View, bool Held)
{
	if (Mode == LandscapeEditMode::Select)
	{
		return false;
	}

	auto hit = View->RayAtCursor(1000, 1000);

	if (!hit.Hit || hit.HitComponent->GetRootObject() != Edited)
	{
		return true;
	}
	Vector3 RelativeCoordinates = Edited->Component->WorldTransform.Inverse().ApplyTo(hit.ImpactPoint);
	View->SceneChanged();

	switch (Mode)
	{
	case LandscapeEditMode::Shape:
		GrowArea(RelativeCoordinates);
		break;
	case LandscapeEditMode::Flatten:
		FlattenArea(RelativeCoordinates, Held);
		break;
	case LandscapeEditMode::Smooth:
		SmoothArea(RelativeCoordinates, Held);
		break;
	}

	return true;
}

engine::editor::LandscapeObjectEditor::LandscapeObjectEditor()
{
	this->Type = LandscapeObject::ObjectType;
}

void engine::editor::LandscapeObjectEditor::GrowArea(Vector3 RelativeCoordinates)
{
	float Direction = input::IsKeyHeld(input::Key::SHIFT) ? -1.0f : 1.0f;
	int64 StartX = std::round(RelativeCoordinates.X);
	int64 StartY = std::round(RelativeCoordinates.Z);

	ApplyEffectToArea(RelativeCoordinates, [this, Direction](LandscapePoint& p, int64 x, int64 y, float dist) {
		float DistanceIntensity = std::max(this->BrushSize - dist, 0.0f) / BrushSize;

		DistanceIntensity = DistanceIntensity * DistanceIntensity * (3.0f - 2.0 * DistanceIntensity);

		p.Height += stats::DeltaTime * DistanceIntensity * Intensity * Direction;
	});
}

void engine::editor::LandscapeObjectEditor::FlattenArea(Vector3 RelativeCoordinates, bool Held)
{
	int64 StartX = std::round(RelativeCoordinates.X);
	int64 StartY = std::round(RelativeCoordinates.Z);
	float InitialHeight = Held ? FlattenHeight : Edited->Component->Data->GetPointAt(StartX, StartY).Height;

	ApplyEffectToArea(RelativeCoordinates, [this, InitialHeight](LandscapePoint& p, int64 x, int64 y, float dist) {

		float DistanceIntensity = std::max(this->BrushSize - dist, 0.0f) / BrushSize;

		DistanceIntensity = DistanceIntensity * DistanceIntensity * (3.0f - 2.0 * DistanceIntensity);

		float Difference = p.Height - InitialHeight;

		float ChangeAmount = stats::DeltaTime * DistanceIntensity * Intensity;

		if (Difference > ChangeAmount)
		{
			p.Height -= ChangeAmount;

		}
		else if (Difference < -ChangeAmount)
		{
			p.Height += ChangeAmount;
		}
		else
		{
			p.Height = InitialHeight;
		}
	});

	FlattenHeight = InitialHeight;
}

void engine::editor::LandscapeObjectEditor::SmoothArea(Vector3 RelativeCoordinates, bool Held)
{
	int64 StartX = std::round(RelativeCoordinates.X);
	int64 StartY = std::round(RelativeCoordinates.Z);

	int64 MaxX = Edited->Component->Data->Width * LANDSCAPE_CHUNK_SIZE;
	int64 MaxY = Edited->Component->Data->Height * LANDSCAPE_CHUNK_SIZE;

	ApplyEffectToArea(RelativeCoordinates, [this, MaxX, MaxY](LandscapePoint& p, int64 x, int64 y, float dist) {

		float DistanceIntensity = std::max(this->BrushSize - dist, 0.0f) / BrushSize;

		DistanceIntensity = DistanceIntensity * DistanceIntensity * (3.0f - 2.0 * DistanceIntensity);

		float AverageHeight = p.Height;

		for (int64 ix = -1; ix <= 1; ix++)
		{
			if (x + ix < 0 || x + ix > MaxX)
			{
				continue;
			}
			for (int64 iy = -1; iy <= 1; iy++)
			{
				if (y + iy < 0 || y + iy > MaxY)
				{
					continue;
				}
				if (ix == 0 && iy == 0)
				{
					continue;
				}
				AverageHeight += Edited->Component->Data->GetPointAt(x + ix, y + iy).Height;
			}
		}

		AverageHeight /= 9.0f;

		float Difference = (p.Height - AverageHeight) * stats::DeltaTime * Intensity * DistanceIntensity;

		p.Height -= Difference;
	});
}

void engine::editor::LandscapeObjectEditor::ApplyEffectToArea(Vector3 RelativeCoordinates,
	std::function<void(LandscapePoint&, int64, int64, float)> Function)
{
	int64 x = std::round(RelativeCoordinates.X);
	int64 y = std::round(RelativeCoordinates.Z);

	std::lock_guard g{ Edited->Component->Data->Lock };

	int64 IntRange = std::ceil(this->BrushSize);

	for (int64 ix = x - IntRange; ix < x + IntRange; ix++)
	{
		if (ix > Edited->Component->Data->Width * LANDSCAPE_CHUNK_SIZE)
		{
			continue;
		}
		for (int64 iy = y - IntRange; iy < y + IntRange; iy++)
		{
			if (iy > Edited->Component->Data->Height * LANDSCAPE_CHUNK_SIZE)
			{
				continue;
			}

			if (ix < 0 || iy < 0)
			{
				continue;
			}

			auto& p = Edited->Component->Data->GetPointAt(ix, iy);
			Function(p, ix, iy, Vector3::Distance(Vector3(ix, iy, 0), Vector3(x, y, 0)));
		}
	}

	Edited->Component->Data->InitializeNormalForRange(
		RelativeCoordinates.X - IntRange - 1, RelativeCoordinates.Z - IntRange - 1,
		IntRange * 2 + 2, IntRange * 2 + 2);

	Edited->Component->IsDirty = true;
	Edited->Component->Data->Changed = true;
}
