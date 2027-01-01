#include "ScriptEditorUI.h"
#include <Core/File/FileUtil.h>
#include <Editor/UI/EditorUI.h>
#include <Core/File/JsonSerializer.h>
#include <filesystem>
#include <Editor/UI/Panels/ClassBrowser.h>
#include <Engine/Engine.h>
#include <Engine/Script/ScriptSubsystem.h>
#include <Editor/UI/Elements/Checkbox.h>
#include <Editor/Settings/EditorSettings.h>
#include <Editor/UI/Windows/SettingsWindow.h>
#include <Editor/UI/CodeEditorTheme.h>
#include <Engine/MainThread.h>
#include <Engine/File/Resource.h>
#include <kui/App.h>
#include <algorithm>

using namespace kui;
using namespace engine;
using namespace engine::editor;
using namespace engine::script;

engine::editor::ScriptEditorUI::ScriptEditorUI(kui::UIBox* Background, bool IsFloating,
	kui::Font* TextFont, kui::Font* ScriptFont, thread::ThreadMessagesRef Queue)
{
	this->Queue = Queue;
	this->ScriptFont = ScriptFont;
	this->TextFont = TextFont;
	this->Background = Background;
	this->IsFloating = IsFloating;

	ScriptToolbar = new Toolbar(!IsFloating, IsFloating ? EditorUI::Theme.DarkBackground : -1);
	ScriptToolbar->AddButton("Save", EditorUI::Asset("Save.png"), [this]() {
		Save();
	});

	ScriptToolbar->AddButton("Undo", EditorUI::Asset("Undo.png"), [this]() {
		GetSelectedTab()->Provider->Undo();
	});

	ScriptToolbar->AddButton("Redo", EditorUI::Asset("Redo.png"), [this]() {
		GetSelectedTab()->Provider->Redo();
	});

	ScriptToolbar->AddDropdown("Settings", EditorUI::Asset("Settings.png"),
		[this]() -> std::vector<DropdownMenu::Option> {
		auto TrimWhitespace = Settings::GetInstance()->Script.GetSetting("trimWhitespace", true).GetBool();
		auto UseVerticalTabs = Settings::GetInstance()->Script.GetSetting("useVerticalTabs", true).GetBool();
		auto ShowMiniMap = Settings::GetInstance()->Script.GetSetting("miniMap", true).GetBool();

		return {
			DropdownMenu::Option{
				.Name = "Trim whitespace on save",
				.Icon = TrimWhitespace ? EditorUI::Asset("Check.png") : "",
				.OnClicked = [TrimWhitespace]() {
					Settings::GetInstance()->Script.SetSetting("trimWhitespace", !TrimWhitespace);
				},
			},
			DropdownMenu::Option{
				.Name = "Use vertical document tab list",
				.Icon = UseVerticalTabs ? EditorUI::Asset("Check.png") : "",
				.OnClicked = [UseVerticalTabs]() {
					Settings::GetInstance()->Script.SetSetting("useVerticalTabs", !UseVerticalTabs);
				},
			},
			DropdownMenu::Option{
				.Name = "Show editor MiniMap",
				.Icon = ShowMiniMap ? EditorUI::Asset("Check.png") : "",
				.OnClicked = [ShowMiniMap]() {
					Settings::GetInstance()->Script.SetSetting("miniMap", !ShowMiniMap);
				},
				.Separator = true,
			},
			DropdownMenu::Option{
				.Name = "Open all script settings",
				.Icon = EditorUI::Asset("Open.png"),
				.OnClicked = []() {
					new SettingsWindow("Script Editor");
				},
			},
		};
	});

	ScriptToolbar->SetLeftPadding(0);

	SeparatorBackgrounds[0] = new UIBackground(true, 0, EditorUI::Theme.BackgroundHighlight,
		SizeVec(1_px, UISize::Parent(1)));
	SeparatorBackgrounds[1] = new UIBackground(true, 0, EditorUI::Theme.BackgroundHighlight,
		SizeVec(UISize::Parent(1), 1_px));

	Background->SetHorizontal(true);
	CenterBox = new UIBox(false);
	VerticalTabBox = new UIScrollBox(false, 0, true);
	VerticalTabBox->SetMinWidth(189_px);
	VerticalTabBox->SetMinHeight(UISize::Parent(1));
	VerticalTabBox->SetMaxHeight(VerticalTabBox->GetMinSize().Y);
	VerticalTabBox->SetPadding(1_px, 1_px, 0, 0);
	HorizontalTabBox = new UIScrollBox(true, 0, false);

	HorizontalTabBox->SetMinWidth(UISize::Parent(1));
	HorizontalTabBox->SetMinHeight(20_px);

	if (IsFloating)
	{
		VerticalTabBackground = new UIBackground(true, 0, EditorUI::Theme.DarkBackground);

		Background->AddChild(VerticalTabBackground
			->SetMinHeight(UISize::Parent(1))
			->AddChild(VerticalTabBox));
	}
	else
	{
		Background->AddChild(VerticalTabBox);
	}

	Background->AddChild(
		SeparatorBackgrounds[0]
		->SetPadding(1_px, 1_px, 0, 0));
	Background->AddChild(CenterBox);

	CenterBox->AddChild(ScriptToolbar);
	CenterBox->AddChild(HorizontalTabBox);

	EditorBox = new UIBox(true);

	CenterBox->AddChild(EditorBox
		->SetPadding(5_px));
	CenterBox->AddChild((SeparatorBackgrounds[1])
		->SetPadding(0, 0, 0, 1_px));

	StatusText = new UIText(12_px, EditorUI::Theme.Text, "Script status", TextFont);

	BreakpointPreview = new UIBackground(true, 0, EditorUI::Theme.CodeTheme.DebugBreakpoint, 12_px);
	BreakpointPreview->SetCorner(6_px);
	BreakpointPreview->IsCollapsed = true;
	BreakpointPreview->SetOpacity(0.5f);

	CenterBox->AddChild(StatusText
		->SetPadding(2_px, 2_px, 5_px, 5_px));

	AddShortcut(Key::s, ShortcutModifiers{ .Ctrl = true }, [this] {
		Save();
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::z, ShortcutModifiers{ .Ctrl = true }, [this] {
		GetSelectedTab()->Provider->Undo();
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::y, ShortcutModifiers{ .Ctrl = true }, [this] {
		GetSelectedTab()->Provider->Redo();
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::F12, {}, [this] {
		auto Hovered = GetSelectedTab()->Provider->GetSymbolAt(GetSelectedTab()->Editor->SelectionEnd);

		if (Hovered.GetDefinition)
		{
			auto Def = Hovered.GetDefinition();
			NavigateTo(Def.File, Def.Token.position);
			EditorUI::SetStatusMessage(str::Format("Navigated to definition of '%s'",
				Def.Token.string.c_str()), EditorUI::StatusType::Info);
		}
		else
		{
			EditorUI::SetStatusMessage("No definition available", EditorUI::StatusType::Warning);
		}
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::ESCAPE, {}, [this]() {
		CloseSearch();
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::f, ShortcutModifiers{ .Ctrl = true }, [this]() {
		if (SearchUI)
		{
			delete SearchUI;
		}

		if (!GetSelectedTab())
		{
			return;
		}

		SearchUI = new TextEditorSearchElement();
		SearchUI->SetHorizontalAlign(UIBox::Align::Reverse);

		UpdateSearchPosition();

		SearchUI->options->AddChild(new UICheckbox(SearchMatchCase, [this] {
			SearchMatchCase = !SearchMatchCase;
		}));

		SearchUI->close->OnClicked = std::bind(&ScriptEditorUI::CloseSearch, this);

		SearchUI->search->OnChanged = [this] {
			auto& Input = Window::GetActiveWindow()->Input;

			if (Input.IsKeyDown(Key::ESCAPE))
			{
				CloseSearch();
			}
			else if (Input.IsKeyDown(Key::RETURN))
			{
				RunSearch();
			}
		};

		SearchUI->find->btn->OnClicked = std::bind(&ScriptEditorUI::RunSearch, this);

		GetSelectedTab()->Provider->CloseAutoComplete();
		GetSelectedTab()->Editor->StopEdit();

		SearchUI->search->Edit();
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::TAB, ShortcutModifiers{ .Ctrl = true }, [this] {
		if (!Switcher)
		{
			if (SelectedTab >= this->Tabs.size() - 1)
			{
				OpenTab(0);
			}
			else
			{
				OpenTab(SelectedTab + 1);
			}
			OpenTabSwitcher();
		}
		else
		{
			if (SelectedTab >= this->Tabs.size() - 1)
			{
				SwitchToTab(0);
			}
			else
			{
				SwitchToTab(SelectedTab + 1);
			}
		}
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::TAB, ShortcutModifiers{ .Shift = true, .Ctrl = true, }, [this] {
		if (!Switcher)
		{
			if (SelectedTab == 0)
			{
				OpenTab(Tabs.size() - 1);
			}
			else
			{
				OpenTab(SelectedTab - 1);
			}
			OpenTabSwitcher();
		}
		else
		{
			SwitchToTab(SelectedTab > 0 ? SelectedTab - 1 : Tabs.size());
		}
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::UP, ShortcutModifiers{ .Ctrl = true }, [this] {
		SwitchToTab(SelectedTab > 1 ? SelectedTab - 1 : 0);
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::DOWN, ShortcutModifiers{ .Ctrl = true }, [this] {
		SwitchToTab(SelectedTab + 1);
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::LEFT, ShortcutModifiers{ .Ctrl = true }, [this] {
		SwitchToTab(SelectedTab > 10 ? SelectedTab - 10 : 0);
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::RIGHT, ShortcutModifiers{ .Ctrl = true }, [this] {
		SwitchToTab(SelectedTab + 10);
	}, ShortcutOptions::AllowInText);

	AddShortcut(Key::w, ShortcutModifiers{ .Ctrl = true }, [this] {
		if (GetSelectedTab())
		{
			CloseTab(SelectedTab);
		}
	}, ShortcutOptions::AllowInText);

	auto LastState = GetSavedEditorState();
	for (auto& i : LastState.ActiveTabs)
	{
		AddTab(i);
		if (LastState.OpenedTab == i)
		{
			SelectedTab = Tabs.size() - 1;
		}
	}
	SortTabs();

	this->ScriptEditorContext::Initialize();

	EditorUI::Instance->AssetsProvider->OnChanged.Add(this, [this] {
		resource::ScanForAssets();
		UpdateFilesList([this] {
			std::set<ScriptEditorProvider*> ClosedTabs;

			for (auto& i : this->Tabs)
			{
				if (!resource::FileExists(i.Provider->EditedFile))
				{
					ClosedTabs.insert(i.Provider);
				}
				else
				{
					i.Provider->UpdateFileData({});
				}
			}

			for (auto& i : ClosedTabs)
			{
				CloseTab(GetTabIndex(i));
			}
		}, this->Queue);
	});

	if (GetSelectedTab())
	{
		// Make the initially selected editor loaded
		GetSelectedTab()->Editor->Reload();
	}
	InitializeSettings();

	UpdateEditorTabs();
}

engine::editor::ScriptEditorUI::~ScriptEditorUI()
{
	if (EditorUI::Instance)
	{
		EditorUI::Instance->AssetsProvider->OnChanged.Remove(this);
	}
	SaveEditorState();
	Settings::GetInstance()->Script.RemoveListener(this);

	Quit = true;

	if (SearchUI)
	{
		delete SearchUI;
	}
	if (CurrentSearch)
	{
		delete CurrentSearch;
	}

	for (auto& i : Tabs)
	{
		std::map<size_t, EditorBreakpoint> BreakpointsCopy = i.Breakpoints;

		for (auto& j : BreakpointsCopy)
		{
			RemoveBreakpoint(&i, j.first);
		}

		if (i.MiniMap)
			delete i.MiniMap;
		delete i.Editor;
		resource::RemoveListener(i.Provider);
		delete i.Provider;
	}


	BreakpointPreview->SetCurrentScrollObject((ScrollObject*)nullptr);
	delete BreakpointPreview;
}

void engine::editor::ScriptEditorUI::Update()
{
	if (ShouldUpdateTabs)
	{
		UpdateEditorTabs();
	}

	if (Switcher)
	{
		Window::GetActiveWindow()->UI.KeyboardFocusBox = Switcher;
	}

	if (Switcher && !Window::GetActiveWindow()->Input.IsKeyDown(Key::CTRL))
	{
		CloseTabSwitcher();
		if (GetSelectedTab())
		{
			GetSelectedTab()->Editor->Edit();
		}
	}

	auto Selected = GetSelectedTab();

	if (SearchUI)
	{
		SearchUI->IsVisible = this->IsVisible;
	}
	BreakpointPreview->IsCollapsed = true;
	BreakpointPreview->IsVisible = false;

	if (Selected)
	{
		Selected->Editor->IsVisible = this->IsVisible;
		if (this->IsVisible)
		{
			if (Selected->MiniMap)
			{
				Selected->MiniMap->Update();
			}
			this->StatusText->SetText(str::Format("%s | Errors: %i",
				Selected->Provider->EditedFile.c_str(), this->Errors[Selected->Provider->EditedFile].size()));

			auto ParentWindow = Window::GetActiveWindow();

			auto& Hovered = ParentWindow->UI.HoveredBox;
			auto& Input = ParentWindow->Input;

			if (Hovered && Hovered->IsChildOf(Selected->Editor) && !UIScrollBox::IsDraggingScrollBox
				&& Input.MousePosition.X < Selected->Editor->GetScreenPosition().X
				+ UISize::Pixels(Selected->Editor->LeftMargin).GetScreen().X)
			{
				size_t Line = Selected->Editor->ScreenToEditor(Input.MousePosition).Line;

				BreakpointPreview->SetPosition(GetBreakpointPosition(Selected->Editor, Line));
				BreakpointPreview->MoveToFront();
				BreakpointPreview->SetCurrentScrollObject(Selected->Editor->EditorScrollBox);
				BreakpointPreview->IsCollapsed = false;
				BreakpointPreview->IsVisible = true;
				BreakpointPreview->SetColor(Selected->Provider->DebugBreakpointColor);

				if (Input.IsLMBClicked)
				{
					if (Selected->Breakpoints.contains(Line))
					{
						RemoveBreakpoint(Selected, Line);
					}
					else
					{
						InsertBreakpoint(Selected, Line);
					}
					BreakpointPreview->RedrawElement();
				}
			}
		}
		else if (Selected->Editor->IsEdited)
		{
			Selected->Editor->StopEdit();
		}
	}

	for (auto& Tab : Tabs)
	{
		Tab.Editor->SetMinWidth(EditorBox->GetUsedSize().X);
		Tab.Editor->SetMinHeight(EditorBox->GetUsedSize().Y);
		Tab.Editor->SetMaxWidth(EditorBox->GetUsedSize().X);
		Tab.Editor->SetMaxHeight(EditorBox->GetUsedSize().Y);
		Tab.Editor->SetPosition(EditorBox->GetScreenPosition());
		Tab.Provider->AllowArrowKeys = !Switcher;
		if (&Tab != Selected || !this->IsVisible)
		{
			Tab.Provider->ClearHovered();
		}

		for (auto& i : Tab.Breakpoints)
		{
			i.second.Icon->IsVisible = Tab.Editor->IsVisible;
		}
	}
}

void engine::editor::ScriptEditorUI::HighlightLine(string File, size_t Line)
{
	NavigateTo(File, ds::TokenPos(0, 0, Line));

	GetSelectedTab()->Provider->DebugBreakpointLine = Line;
	GetSelectedTab()->Editor->RefreshHighlights();
}

void engine::editor::ScriptEditorUI::LoadEditorServerConnection(ServerConnection* Connection)
{
	this->EditorServer = Connection;

	for (auto& i : Tabs)
	{
		i.Provider->LoadConnection(Connection);
	}
}

size_t engine::editor::ScriptEditorUI::GetTabIndex(ScriptEditorProvider* Provider)
{
	for (size_t i = 0; i < Tabs.size(); i++)
	{
		if (Tabs[i].Provider == Provider)
		{
			return i;
		}
	}
	return SIZE_MAX;
}

void engine::editor::ScriptEditorUI::InsertBreakpoint(ScriptEditorTab* ToTab, size_t Line)
{
	auto Icon = new UIBackground(true, 0, Vec3f(1, 0, 0), 12_px);
	Icon->SetCorner(6_px);
	Icon->SetCurrentScrollObject(ToTab->Editor->EditorScrollBox);
	Icon->SetPosition(GetBreakpointPosition(ToTab->Editor, Line));

	ToTab->Breakpoints.insert({ Line, EditorBreakpoint{ .Line = Line, .Icon = Icon } });

	thread::MainThreadQueue->Run([this, File = ToTab->Provider->EditedFile, Line = Line] {
		ScriptSubsystem::Instance->AddBreakpoint(File, Line);
	});
}

void engine::editor::ScriptEditorUI::RemoveBreakpoint(ScriptEditorTab* ToTab, size_t Line)
{
	delete ToTab->Breakpoints[Line].Icon;
	ToTab->Breakpoints.erase(Line);
	if (thread::IsMainThread)
	{
		ScriptSubsystem::Instance->RemoveBreakpoint(ToTab->Provider->EditedFile, Line);
	}
	else
	{
		thread::ExecuteOnMainThread([this, File = ToTab->Provider->EditedFile, Line = Line] {
			ScriptSubsystem::Instance->RemoveBreakpoint(File, Line);
		});
	}
}

void engine::editor::ScriptEditorUI::SaveHistoryItem(ScriptEditorProvider* Provider)
{
	auto& SelStart = Provider->ParentEditor->SelectionStart;

	SwitchHistory.push_back(SymbolDefinition{
		.Token = ds::Token("", ds::TokenPos(SelStart.Line, SelStart.Column)),
		.File = Provider->EditedFile,
		});
}

kui::Vec2f engine::editor::ScriptEditorUI::GetBreakpointPosition(kui::UITextEditor* Editor, size_t Line)
{
	float Pos = Editor->EditorToScreen(EditorPosition(0, Line)).Y;

	float HalfSize = Editor->CharSize.Y / 2 - UISize::Pixels(6).GetScreen().Y;
	return Vec2f(EditorBox->GetScreenPosition().X, Pos + HalfSize);
}

void engine::editor::ScriptEditorUI::UpdateTabSize(ScriptEditorTab* Tab)
{
	if (Tab)
	{
		Tab->Editor->SetMinWidth(EditorBox->GetUsedSize().X);
		Tab->Editor->SetMinHeight(EditorBox->GetUsedSize().Y);
		Tab->Editor->SetMaxWidth(EditorBox->GetUsedSize().X);
		Tab->Editor->SetMaxHeight(EditorBox->GetUsedSize().Y);
		Tab->Editor->SetPosition(EditorBox->GetScreenPosition());
		Tab->Editor->UpdateElement();

		if (Tab->MiniMap)
			Tab->MiniMap->ReGenerate = true;

		for (auto& i : Tab->Breakpoints)
		{
			i.second.Icon->SetColor(Tab->Provider->DebugBreakpointColor);
			i.second.Icon->SetPosition(GetBreakpointPosition(Tab->Editor, i.second.Line));
		}
	}
}

ScriptEditorTab* engine::editor::ScriptEditorUI::GetSelectedTab()
{
	if (SelectedTab >= Tabs.size())
	{
		return nullptr;
	}
	return &Tabs[SelectedTab];
}

void engine::editor::ScriptEditorUI::CloseTab(size_t Index)
{
	if (SelectedTab >= Index && SelectedTab > 0)
	{
		SelectedTab--;
	}

	for (auto& i : Tabs[Index].Breakpoints)
	{
		delete i.second.Icon;
	}

	for (auto& i : Tabs[Index].Breakpoints)
	{
		RemoveBreakpoint(&Tabs[Index], i.first);
	}

	if (Tabs[Index].MiniMap)
		delete Tabs[Index].MiniMap;
	delete Tabs[Index].Editor;
	delete Tabs[Index].Provider;

	Tabs.erase(Tabs.begin() + Index);
	SortTabs();
	ShouldUpdateTabs = true;
	if (auto Tab = GetSelectedTab())
	{
		Tab->Editor->Reload();
	}

	BreakpointPreview->SetCurrentScrollObject((ScrollObject*)nullptr);
}

void engine::editor::ScriptEditorUI::CloseSearch()
{
	if (SearchUI)
	{
		delete SearchUI;
		SearchUI = nullptr;
		GetSelectedTab()->Editor->KeepSelection = true;
		GetSelectedTab()->Editor->Edit();
	}
}

void engine::editor::ScriptEditorUI::RunSearch()
{
	auto Tab = GetSelectedTab();

	if (this->CurrentSearch && (SearchMatchCase ? (this->CurrentSearch->Query != SearchUI->search->GetText())
		: (this->CurrentSearch->Query != str::Lower(SearchUI->search->GetText()))
		|| SearchMatchCase != CurrentSearch->MatchCase))
	{
		delete this->CurrentSearch;
		this->CurrentSearch = nullptr;
	}

	if (!this->CurrentSearch)
	{
		this->CurrentSearch = Tab->Provider->StartSearch(SearchUI->search->GetText(), SearchMatchCase);
		SearchGotAnyResults = false;
	}

	auto Next = CurrentSearch->Next();

	if (Next)
	{
		SearchGotAnyResults = true;
		Tab->Provider->NavigateTo(*Next, EditorPosition(Next->Column + CurrentSearch->Query.size(),
			Next->Line), false);
	}
	else
	{
		if (SearchGotAnyResults)
		{
			app::MessageBox(str::Format("No more search results for '%s'", CurrentSearch->Query.c_str()),
				"Search", app::MessageType::Warn);
		}
		else
		{
			app::MessageBox(str::Format("No matches found for '%s'", CurrentSearch->Query.c_str()),
				"Search", app::MessageType::Warn);
		}
		delete this->CurrentSearch;
		this->CurrentSearch = nullptr;
	}
	SearchUI->search->Edit();
}

void engine::editor::ScriptEditorUI::UpdateSearchPosition()
{
	auto Tab = GetSelectedTab();
	if (SearchUI && Tab)
	{
		auto Size = EditorBox->GetUsedSize().GetScreen();

		if (Tab->Editor->EditorScrollBox->GetScrollBarBackground()->IsVisible)
		{
			Size = Size - SizeVec(UISize::Pixels(GetSelectedTab()->Editor->EditorScrollBox->ScrollBarWidth + 5),
				0).GetScreen();
		}

		SearchUI->SetMinWidth(Size.X);
		SearchUI->SetMinHeight(Size.Y);
		SearchUI->SetMaxWidth(Size.X);
		SearchUI->SetMaxHeight(Size.Y);
		SearchUI->SetPosition(EditorBox->GetScreenPosition());
	}
}

void engine::editor::ScriptEditorUI::OpenTabSwitcher()
{
	CloseTabSwitcher();
	if (Tabs.empty())
	{
		return;
	}

	this->Switcher = new TabSwitcher();

	UIBox* Column = nullptr;
	size_t Count = 0;
	for (size_t it = 0; it < Tabs.size(); it++)
	{
		auto& i = Tabs[it];

		if (Count >= 10)
		{
			Column = nullptr;
			Count = 0;
		}

		auto Item = new TabSwitcherItem();

		bool Selected = SelectedTab == it;

		Item->SetName(i.TabName->GetText());
		Item->SetBorder(Selected ? 1_px : 0);
		Item->SetBackground(Selected ? EditorUI::Theme.HighlightDark : EditorUI::Theme.Background);
		SwitchItems.push_back(Item);

		if (!Column)
		{
			Column = new UIBox(false);
			Switcher->items->AddChild(Column);
		}

		Column->AddChild(Item);
		Count++;
	}
	Window::GetActiveWindow()->UI.RedrawUI();
}

void engine::editor::ScriptEditorUI::CloseTabSwitcher()
{
	if (Switcher)
	{
		delete Switcher;
		Switcher = nullptr;
		SwitchItems.clear();
		Window::GetActiveWindow()->UI.KeyboardFocusBox = nullptr;
	}
}

void engine::editor::ScriptEditorUI::SwitchToTab(size_t NewTabIndex)
{
	NewTabIndex = std::min(NewTabIndex, this->Tabs.size() - 1);
	if (!Switcher)
	{
		return;
	}

	SwitchItems[SelectedTab]->SetBackground(EditorUI::Theme.Background);
	SwitchItems[SelectedTab]->SetBorder(0);
	OpenTab(NewTabIndex);
	SwitchItems[NewTabIndex]->SetBackground(EditorUI::Theme.HighlightDark);
	SwitchItems[NewTabIndex]->SetBorder(1_px);
}

void engine::editor::ScriptEditorUI::InitializeSettings()
{
	Settings::GetInstance()->Script.ListenToSetting(this, "miniMap", [this](SerializedValue val) {
		if (val.GetBool())
		{
			for (auto& i : this->Tabs)
			{
				i.MiniMap = new ScriptMiniMap(i.Editor, i.Provider, Queue);
				i.MiniMap->BackgroundColor = EditorUI::Theme.Background;
			}
		}
		else
		{
			for (auto& i : this->Tabs)
			{
				delete i.MiniMap;
				i.MiniMap = nullptr;
			}
		}
	}, Queue);

	Settings::GetInstance()->Script.ListenToSetting(this, "useVerticalTabs", [this](SerializedValue val) {
		UseVerticalTabs = val.GetBool();
		UpdateEditorTabs();
		OnResized(Size);
	}, Queue);

	UseVerticalTabs = Settings::GetInstance()->Script.GetSetting("useVerticalTabs", true).GetBool();
}

void engine::editor::ScriptEditorUI::AddTab(string File)
{
	auto& NewTab = this->Tabs.emplace_back();
	NewTab.Provider = new ScriptEditorProvider(File, this, Queue);

	NewTab.Provider->Keywords = {
		"if",
		"else",
		"for",
		"while",
		"null",
		"true",
		"false",
		"new",
		"break",
		"continue",
		"using",
		"module",
		"_",
		"virtual",
		"override",
		"var",
		"class",
		"struct",
		"return",
		"not",
		"or",
		"and",
		"const",
		"fn",
		"enum",
		"async",
		"await",
		"as",
		"is",
		"interface"
	};

	if (file::Extension(File) == "kui")
	{
		NewTab.Provider->Keywords.insert("element");
		NewTab.Provider->Keywords.insert("child");
		NewTab.Provider->Keywords.insert("global");
		NewTab.Provider->Keywords.insert("horizontal");
		NewTab.Provider->Keywords.insert("vertical");
		NewTab.Provider->Keywords.insert("centered");
		NewTab.Provider->Keywords.insert("reverse");
		NewTab.Provider->Keywords.insert("default");
		NewTab.Provider->Keywords.insert("script");
	}

	EditorUI::Theme.CodeTheme.ApplyToScript(NewTab.Provider);
	if (Loaded)
	{
		NewTab.Provider->ScanFile();
	}
	NewTab.Editor = new UITextEditor(NewTab.Provider, ScriptFont, this->Tabs.size() == 1);
	NewTab.Editor->LeftMargin = 16;
	if (EditorServer)
	{
		NewTab.Provider->LoadConnection(EditorServer);
	}

	if (Settings::GetInstance()->Script.GetSetting("miniMap", true).GetBool())
	{
		NewTab.MiniMap = new ScriptMiniMap(NewTab.Editor, NewTab.Provider, Queue);
		NewTab.MiniMap->BackgroundColor = EditorUI::Theme.Background;
	}
	UpdateEditorTabs();
}

void engine::editor::ScriptEditorUI::OpenTab(size_t Tab)
{
	if (SelectedTab == Tab)
	{
		return;
	}

	if (auto Previous = GetSelectedTab())
	{
		Previous->Provider->ClearHovered();
		Previous->Provider->CloseAutoComplete();
		Previous->Editor->StopEdit();
		Previous->Editor->Unload();
	}

	CloseSearch();
	SelectedTab = Tab;
	GetSelectedTab()->Editor->Reload();
	ShouldUpdateTabs = true;
	OnResized(Size);
}

void engine::editor::ScriptEditorUI::UpdateEditorTabs()
{
	ShouldUpdateTabs = false;
	VerticalTabBox->DeleteChildren();
	HorizontalTabBox->DeleteChildren();
	VerticalTabBox->IsCollapsed = !UseVerticalTabs;
	HorizontalTabBox->IsCollapsed = UseVerticalTabs;
	auto TabBox = UseVerticalTabs ? VerticalTabBox : HorizontalTabBox;

	auto* Selected = GetSelectedTab();

	for (size_t i = 0; i < Tabs.size(); i++)
	{
		auto& t = Tabs[i];
		t.Editor->IsVisible = false;

		auto Background = IsFloating && UseVerticalTabs ? EditorUI::Theme.DarkBackground : EditorUI::Theme.Background;

		Vec3f BgColor = Selected == &t ? EditorUI::Theme.HighlightDark : Background;
		Vec3f OutlineColor = Selected == &t ? EditorUI::Theme.Highlight1 : Background;

		string Name = file::FileName(t.Provider->EditedFile);

		t.TabName = new UIText(12_px, EditorUI::Theme.Text, Name, TextFont);
		if (!Tabs[i].IsSaved)
		{
			t.TabName->SetText(Name + "*");
		}

		if (UseVerticalTabs)
		{
			t.TabName->SetTextWidthOverride(152_px);
		}

		t.TabName->SetWrapEnabled(true, 152_px);
		t.TabName->SetMaxWraps(0);

		auto btn = new UIButton(true, 0, BgColor, [this, i]() {
			OpenTab(i);
		});

		if (Selected != &t)
		{
			btn->SetHoveredColor(EditorUI::Theme.HighlightDark);
			btn->SetPressedColor(EditorUI::Theme.HighlightDark);
		}

		TabBox->AddChild(btn
			->SetBorder(1_px, OutlineColor)
			->SetCorner(EditorUI::Theme.CornerSize)
			->SetVerticalAlign(UIBox::Align::Centered)
			->SetPadding(5_px, 0, 5_px, 5_px)
			->AddChild(t.TabName
				->SetPadding(4_px))
			->AddChild((new UIButton(true, 0, EditorUI::Theme.Text, [this, i]() {
			CloseTab(i);
		}))
				->SetUseImage(true, EditorUI::Asset("X.png"))
				->SetMinSize(12_px)
				->SetPadding(4_px)));
	}
}

void engine::editor::ScriptEditorUI::Save()
{
	if (Engine::IsPaused)
	{
		EditorUI::SetStatusMessage("Cannot save scripts while the engine is paused.", EditorUI::StatusType::Warning);
		return;
	}

	auto Tab = GetSelectedTab();

	if (Tab)
	{
		if (Settings::GetInstance()->Script.GetSetting("trimWhitespace", true).GetBool())
		{
			Tab->Provider->TrimWhitespace(Tab->Editor->SelectionEnd.Line);
		}

		BufferStream OutStream;
		string Content = Tab->Provider->GetContent();
		OutStream.Write(reinterpret_cast<uByte*>(Content.data()), Content.size());

		OutStream.ResetStreamPosition();

		EditorUI::Instance->AssetsProvider->SaveToFile(Tab->Provider->EditedFile, &OutStream, OutStream.GetSize());
		Tab->TabName->SetText(file::FileName(Tab->Provider->EditedFile));
		Tab->IsSaved = true;

		auto fn = [] {
			bool CompileResult = Engine::Instance->GetSubsystem<ScriptSubsystem>()->Reload();
			if (CompileResult)
			{
				EditorUI::SetStatusMessage("Compiled scripts", EditorUI::StatusType::Info);
			}
			else
			{
				EditorUI::SetStatusMessage("Failed to compile scripts", EditorUI::StatusType::Error);
			}

			EditorUI::ForEachPanel<ClassBrowser>([](ClassBrowser* Browser) {
				Browser->UpdateItems();
			});
		};

		if (!thread::IsMainThread)
		{
			thread::ExecuteOnMainThread(fn);
		}
		else
		{
			fn();
		}
	}
	else
	{
		EditorUI::SetStatusMessage("Could not save scripts because no file is active.", EditorUI::StatusType::Warning);
	}
}

ScriptEditorUI::EditorState engine::editor::ScriptEditorUI::GetSavedEditorState()
{
	EditorState Result;

	string StateFile = GetEditorStateFile();

	if (!std::filesystem::exists(StateFile))
	{
		Result.ActiveTabs = GetLegacyLastOpenedFiles();
		return Result;
	}

	try
	{
		auto State = JsonSerializer::FromFile(StateFile);

		for (auto& i : State.At("tabs").GetArray())
		{
			Result.ActiveTabs.insert(i.GetString());
		}
		if (State.Contains("selectedTab"))
		{
			Result.OpenedTab = State.At("selectedTab").GetString();
		}

		return Result;
	}
	catch (SerializeException& e)
	{
		Log::Warn(str::Format("Failed to load saved script editor state from file %s: %s",
			StateFile.c_str(), e.what()));
		return {};
	}

	return EditorState();
}

std::set<string> engine::editor::ScriptEditorUI::GetLegacyLastOpenedFiles()
{
	string TabsFile = GetOpenedTabsFile();

	if (!std::filesystem::exists(TabsFile))
	{
		return std::set<string>();
	}

	try
	{
		auto Files = JsonSerializer::FromFile(TabsFile);

		std::set<string> FoundFiles;

		for (auto& i : Files.GetArray())
		{
			FoundFiles.insert(i.GetString());
		}
		return FoundFiles;
	}
	catch (SerializeException& e)
	{
		Log::Warn(str::Format("Failed to load last saved tabs from the file %s: %s", TabsFile.c_str(), e.what()));
		return {};
	}
}

void engine::editor::ScriptEditorUI::SaveEditorState()
{
	std::vector<SerializedData> Result;

	std::vector<SerializedValue> SavedTabs;

	for (auto& i : Tabs)
	{
		SavedTabs.push_back(SerializedValue(i.Provider->EditedFile));
	}

	Result.push_back(SerializedData("tabs", SavedTabs));
	if (GetSelectedTab())
	{
		Result.push_back(SerializedData("selectedTab", GetSelectedTab()->Provider->EditedFile));
	}

	JsonSerializer::ToFile(Result, GetEditorStateFile());
}

string engine::editor::ScriptEditorUI::GetOpenedTabsFile()
{
	return EditorUI::Instance->GetProjectDataPath() + "/tabs.json";
}

string engine::editor::ScriptEditorUI::GetEditorStateFile()
{
	return EditorUI::Instance->GetProjectDataPath() + "/scriptEditor.json";
}

bool engine::editor::ScriptEditorUI::HasKeyboardFocus()
{
	return HasFocus;
}

void engine::editor::ScriptEditorUI::SortTabs()
{
	auto Selected = GetSelectedTab() ? GetSelectedTab()->Provider : nullptr;

	std::sort(Tabs.begin(), Tabs.end(), [](const ScriptEditorTab& a, const ScriptEditorTab& b) {
		string AName = file::FileName(a.Provider->EditedFile);
		string BName = file::FileName(b.Provider->EditedFile);
		return AName < BName;
	});

	SelectedTab = std::distance(Tabs.begin(), std::find_if(Tabs.begin(), Tabs.end(),
		[Selected](const ScriptEditorTab& t) {
		return t.Provider == Selected;
	}));
}

void engine::editor::ScriptEditorUI::NavigateTo(string File, std::optional<ds::TokenPos> At)
{
	for (size_t i = 0; i < Tabs.size(); i++)
	{
		if (Tabs[i].Provider->EditedFile != File)
		{
			continue;
		}

		if (SelectedTab == i)
		{
			if (At)
			{
				Tabs[i].Provider->NavigateTo(EditorPosition(At->startPos, At->line),
					EditorPosition(At->endPos, At->line));
			}
			return;
		}
		else
		{
			OpenTab(i);
			if (At)
			{
				Tabs[i].Provider->NavigateTo(EditorPosition(At->startPos, At->line),
					EditorPosition(At->endPos, At->line));
			}
			return;
		}
	}

	AddTab(File);
	OpenTab(Tabs.size() - 1);
	SortTabs();
	if (At)
	{
		GetSelectedTab()->Provider->NavigateTo(EditorPosition(At->startPos, At->line),
			EditorPosition(At->endPos, At->line));
	}
	ShouldUpdateTabs = true;
}

void engine::editor::ScriptEditorUI::OnChange(const string& Name)
{
	for (size_t i = 0; i < Tabs.size(); i++)
	{
		if (Tabs[i].Provider->EditedFile != Name)
		{
			continue;
		}

		if (Tabs[i].IsSaved)
		{
			Tabs[i].TabName->SetText(file::FileName(Name) + "*");
			Tabs[i].IsSaved = false;
		}
		break;
	}
}

void engine::editor::ScriptEditorUI::OnResized(Vec2f NewSize)
{
	this->Size = NewSize;

	if (UseVerticalTabs)
	{
		this->EditorBox->SetMinHeight(this->Size.Y - (76_px).GetScreen().Y);
		this->EditorBox->SetMinWidth(this->Size.X - (201_px).GetScreen().X);
	}
	else
	{
		this->EditorBox->SetMinHeight(this->Size.Y - (105_px).GetScreen().Y);
		this->EditorBox->SetMinWidth(this->Size.X - (11_px).GetScreen().X);
	}
	HorizontalTabBox->SetMinWidth(this->Size.X - (2_px).GetScreen().X);
	HorizontalTabBox->SetMaxWidth(this->Size.X - (2_px).GetScreen().X);
	SeparatorBackgrounds[0]->IsVisible = UseVerticalTabs;
	this->EditorBox->GetAbsoluteParent()->UpdateElement();

	UpdateSearchPosition();
	UpdateTabSize(GetSelectedTab());
}

void engine::editor::ScriptEditorUI::UpdateColors()
{
	StatusText->SetColor(EditorUI::Theme.Text);
	for (auto& i : SeparatorBackgrounds)
	{
		i->SetColor(EditorUI::Theme.BackgroundHighlight);
	}

	if (IsFloating)
	{
		ScriptToolbar->SetToolbarColor(EditorUI::Theme.DarkBackground);
		VerticalTabBackground->SetColor(EditorUI::Theme.DarkBackground);
	}

	for (auto& Tab : Tabs)
	{
		if (Tab.MiniMap)
		{
			Tab.MiniMap->BackgroundColor = EditorUI::Theme.Background;
			Tab.MiniMap->ReGenerate = true;
		}
		EditorUI::Theme.CodeTheme.ApplyToScript(Tab.Provider);
		Tab.Provider->ParentEditor->SelectionColor = EditorUI::Theme.SelectedText;
		Tab.Provider->ParentEditor->CursorColor = EditorUI::Theme.Text;
		Tab.Provider->RefreshAll();
		UpdateEditorTabs();
	}
}

void engine::editor::ScriptEditorUI::ClearDebugHighlights()
{
	for (auto& i : this->Tabs)
	{
		i.Provider->DebugBreakpointLine = SIZE_MAX;
	}
	auto Selected = GetSelectedTab();
	if (Selected)
	{
		Selected->Editor->RefreshHighlights();
	}
}

std::vector<kui::UIBox*> engine::editor::ScriptEditorUI::GetEditorBoxes()
{
	std::vector<kui::UIBox*> Result;

	for (auto& i : this->Tabs)
	{
		Result.push_back(i.Editor);
	}

	return Result;
}
