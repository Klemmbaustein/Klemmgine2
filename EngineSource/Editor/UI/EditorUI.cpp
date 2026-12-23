#include "DropdownMenu.h"
#include "EditorUI.h"
#include "Elements/DroppableBox.h"
#include "Layout/SaveLayout.h"
#include "Panels/AssetBrowser.h"
#include "Panels/ClassBrowser.h"
#include "Panels/ConsolePanel.h"
#include "Panels/ObjectListPanel.h"
#include "Panels/PropertyPanel.h"
#include "Panels/ScenePanel.h"
#include "Panels/ScriptEditorPanel.h"
#include "Panels/Viewport.h"
#include "Panels/DebuggerPanel.h"
#include "Windows/AboutWindow.h"
#include "Windows/BuildWindow.h"
#include "Windows/ProjectSettingsWindow.h"
#include "Windows/SettingsWindow.h"
#include "Windows/PluginManagerWindow.h"
#include <Core/File/JsonSerializer.h>
#include <Editor/Editor.h>
#include <Editor/UI/Windows/ScriptEditorWindow.h>
#include <Editor/Settings/EditorSettings.h>
#include <Engine/Engine.h>
#include <Core/Platform/Platform.h>
#include <Engine/File/Resource.h>
#include <Engine/Graphics/VideoSubsystem.h>
#include <Engine/Input.h>
#include <Engine/Internal/PlatformGraphics.h>
#include <Engine/MainThread.h>
#include <Engine/Objects/MeshObject.h>
#include <Engine/Objects/SoundObject.h>
#include <Engine/Objects/LightObject.h>
#include <Engine/Objects/ParticleObject.h>
#include <Engine/Objects/LandscapeObject.h>
#include <Engine/Objects/ReverbVolumeObject.h>
#include <Engine/Objects/Scene/SceneManager.h>
#include <filesystem>
#include <ItemBrowser.kui.hpp>
#include <MenuBar.kui.hpp>
#include <Editor/Launcher/EditorLauncher.h>
#include <Editor/Assets/ModelAssetType.h>
#include <Editor/Assets/MaterialAssetType.h>
#include <Editor/Assets/ScriptAssetType.h>
#include <Editor/Assets/ShaderAssetType.h>
#include <Editor/Assets/ParticleAssetType.h>
#include <Editor/Assets/SoundAssetType.h>
#include <Editor/Assets/LandscapeAssetType.h>
using namespace engine::editor;
using namespace engine::subsystem;
using namespace engine;
using namespace kui;

static const float StatusBarSize = 24;
static const float MenuBarSize = 24;

EditorUI* EditorUI::Instance = nullptr;
Font* EditorUI::EditorFont = nullptr;
Font* EditorUI::MonospaceFont = nullptr;
EditorTheme EditorUI::Theme;
EditorPanel* EditorUI::FocusedPanel = nullptr;
EditorIcons EditorUI::ObjectIcons;

static std::map<engine::string, Vec3f> FileNameColors =
{
	{ "", Vec3f(0.5f) },
	{ "png", Vec3f(0.4f, 0.2f, 0.6f) },
	{ "kmt", Vec3f(0.4f, 0.7f, 0.3f) },
	{ "kts", Vec3f(0.6f, 0.1f, 0.3f) },
	{ "kmdl", Vec3f(0.3f, 0.4f, 0.7f) },
	{ "dir/", Vec3f(0.7f, 0.5f, 0) },
	{ "ds", Vec3f(0.4f, 0.1f, 0.7f) },
	{ "wav", Vec3f(0.1f, 0.2f, 0.4f) },
	{ "kui", Vec3f(0.4f, 0.1f, 0.7f) },
	{ "prt", Vec3f(0.65f, 0.1f, 0.0f) },
	{ "hmp", Vec3f(0.1f, 0.2f, 0.05f) },
};
static std::map<string, string> FileNameIcons =
{
	{ "", "Document.png" },
	{ "png", "Texture.png" },
	{ "kmt", "Material.png" },
	{ "kts", "Scene.png" },
	{ "kmdl", "Model.png" },
	{ "vert", "VertexShader.png" },
	{ "frag", "FragmentShader.png" },
	{ "ds", "Script.png" },
	{ "wav", "Sound.png" },
	{ "kui", "UIScript.png" },
	{ "prt", "Particle.png" },
	{ "hmp", "HeightMap.png" },
	{ "dir/", "Folder.png" },
};

void engine::editor::EditorUI::StartAssetDrag(DraggedItem With)
{
	if (DraggedBox)
		return;

	CurrentDraggedItem = With;
	CurrentDraggedItem.IsAsset = true;
	auto* NewDragElement = new ItemBrowserButton();
	NewDragElement->UpdateElement();
	NewDragElement->SetBackgroundColor(EditorUI::Theme.DarkBackground2);
	NewDragElement->SetImage(With.Icon);
	NewDragElement->SetColor(With.Color);
	NewDragElement->SetName(With.Name);

	DraggedBox = NewDragElement;
}

void engine::editor::EditorUI::StartDrag(kui::UIBox* bx, bool Centered)
{
	if (DraggedBox)
		return;
	CurrentDraggedItem = DraggedItem();
	CurrentDraggedItem.Centered = Centered;
	CurrentDraggedItem.IsAsset = false;
	DraggedBox = bx;
}

std::pair<engine::string, kui::Vec3f> engine::editor::EditorUI::GetExtIconAndColor(string Extension)
{
	if (!FileNameIcons.contains(Extension))
		Extension = "";

	auto& Icon = FileNameIcons[Extension];

	return { Icon.empty() ? "" : EditorUI::Asset(Icon), FileNameColors[Extension] };
}

void engine::editor::EditorUI::SetStatusMessage(string NewMessage, StatusType Type)
{
	if (thread::IsMainThread)
	{
		SetStatusMainThread(NewMessage, Type);
	}
	else
	{
		thread::ExecuteOnMainThread([NewMessage, Type]() {
			SetStatusMainThread(NewMessage, Type);
		});
	}
}

void engine::editor::EditorUI::SetStatusMainThread(string NewMessage, StatusType Type)
{
	static std::vector<engine::string> IconTypes = { "Info.png", "Warn.png", "Error.png" };

	Instance->CurrentStatus = NewMessage;
	Instance->StatsBarElement->SetText(NewMessage);
	Instance->StatsBarElement->SetIcon(Asset(IconTypes[int(Type)]));
	Instance->StatsBarElement->RedrawElement();
}

void engine::editor::EditorUI::InitTheme()
{
	Theme.LoadFromFile(Settings::GetInstance()->Interface.GetSetting("theme", "Dark").GetString());
}

string engine::editor::EditorUI::GetProjectDataPath()
{
	auto Project = editor::GetRemoteProjectName();

	if (!Project)
	{
		return ".editor";
	}
	return GetEditorConfigPath() + "/Remote/" + *Project + "";
}

void engine::editor::EditorUI::LoadEditorStateConfig()
{
	try
	{
		auto LastState = JsonSerializer::FromFile(GetProjectDataPath() + "/editorState.json");

		if (LastState.Contains("scene"))
		{
			string SceneName = LastState.At("scene").GetString();
			if (!SceneName.empty())
			{
				SceneSubsystem::Current->LoadSceneAsync(SceneName);
			}
		}
	}
	catch (SerializeException& e)
	{
	}
}

void engine::editor::EditorUI::SaveEditorStateConfig()
{
	string LayoutPath = GetLayoutConfigPath();

	std::filesystem::create_directories(GetLayoutConfigPath());
	layout::LayoutToFile(MainRootPanel, LayoutPath + "/lastLayout.k2b");

	try
	{
		SerializedValue FileData = std::vector<SerializedData>({
			SerializedData("scene", Scene::GetMain() ? Scene::GetMain()->Name : SerializedValue())
			});
		JsonSerializer::ToFile(FileData, GetProjectDataPath() + "/editorState.json");
	}
	catch (SerializeException& e)
	{
		Log::Warn(str::Format("Failed to serialize editor state: %s", e.what()));
	}
}

void engine::editor::EditorUI::LoadDefaultLayout()
{
	while (RootPanel->Children.size())
	{
		delete RootPanel->Children[0];
	}

	EditorPanel* Left = new EditorPanel("panel");
	Left->AddChild(new AssetBrowser(), EditorPanel::Align::Tabs);
	Left->AddChild(new ClassBrowser(), EditorPanel::Align::Tabs);

	RootPanel->AddChild(Left->SetWidth(0.15f), EditorPanel::Align::Horizontal);

	EditorPanel* Center = new EditorPanel("panel");
	EditorPanel* LowerPanel = new EditorPanel("panel");
	Center->AddChild((new ConsolePanel())->SetWidth(0.2f), EditorPanel::Align::Vertical);

	auto vp = new Viewport();

	Center->AddChild(vp->SetWidth(1.8f), EditorPanel::Align::Vertical);
	RootPanel->AddChild(Center->SetWidth(0.7f), EditorPanel::Align::Horizontal);
	EditorPanel* Right = new EditorPanel("panel");
	auto Properties = new EditorPanel("panel");
	Right->AddChild(Properties, EditorPanel::Align::Vertical);

	Properties->AddChild(new PropertyPanel(), EditorPanel::Align::Tabs);
	Properties->AddChild(new ScenePanel(), EditorPanel::Align::Tabs);

	Right->AddChild(new ObjectListPanel(), EditorPanel::Align::Vertical);
	RootPanel->AddChild(Right->SetWidth(0.15f), EditorPanel::Align::Horizontal);

	vp->AddChild(new ScriptEditorPanel(), EditorPanel::Align::Tabs, false);
}

engine::editor::EditorUI::EditorUI(AssetListProvider* AssetsProvider)
{
	if (AssetsProvider)
	{
		LoadAssetProvider(AssetsProvider);
	}
	else if (resource::AllowLocalFiles)
	{
		LoadAssetProvider(new FileAssetListProvider());
	}
	Instance = this;
	RegisterDefaultPanels();
	InitTheme();

	AddAssetType(new ModelAssetType());
	AddAssetType(new MaterialAssetType());
	AddAssetType(new ScriptAssetType());
	AddAssetType(new ShaderAssetType());
	AddAssetType(new ParticleAssetType());
	AddAssetType(new SoundAssetType());
	AddAssetType(new LandscapeAssetType());

	ObjectIcons.AddObjectIcon(Asset("Model.png"), MeshObject::ObjectType);
	ObjectIcons.AddObjectIcon(Asset("Sound.png"), SoundObject::ObjectType);
	ObjectIcons.AddObjectIcon(Asset("Light.png"), LightObject::ObjectType);
	ObjectIcons.AddObjectIcon(Asset("Scene.png"), SceneManager::ObjectType);
	ObjectIcons.AddObjectIcon(Asset("Particle.png"), ParticleObject::ObjectType);
	ObjectIcons.AddObjectIcon(Asset("HeightMap.png"), LandscapeObject::ObjectType);
	ObjectIcons.AddObjectIcon(Asset("ReverbVolume.png"), ReverbVolumeObject::ObjectType);

	VideoSubsystem* VideoSystem = Engine::GetSubsystem<VideoSubsystem>();
	VideoSystem->OnResizedCallbacks.Add(this, [this](Vec2ui NewSize) {
		UpdateBackgrounds();
		RootPanel->ShouldUpdate = true;
		RootPanel->UpdateLayout();
	});

	Documentation.Initialize(GetEditorPath());

	UpdateTheme(VideoSystem->MainWindow, false, true);

	if (!MonospaceFont)
	{
		EditorFont = VideoSystem->DefaultFont;
		MonospaceFont = new Font(Asset("EditorMono.ttf"));
		MonospaceFont->CharacterSize *= 1.1f;
		VideoSystem->MainWindow->Markup.AddFont("mono", MonospaceFont);
	}

	Root = new UIBackground(false, -1, Theme.DarkBackground, 2);
	Root
		->SetMinSize(2)
		->SetMaxSize(2);

	MenuBar = new UIBackground(true, 0, Theme.DarkBackground, SizeVec(UISize::Parent(1), UISize::Pixels(MenuBarSize)));
	MenuBar
		->SetVerticalAlign(UIBox::Align::Centered);
	Root->AddChild(MenuBar);

	MainBackground = new UIBox(true, 0);

	Root->AddChild(MainBackground);

	StatsBarElement = new StatusBarElement();
	StatusBar = new UIBackground(true, 0, Theme.DarkBackground,
		SizeVec(UISize::Parent(1), UISize::Pixels(StatusBarSize)));

	Root->AddChild(StatusBar
		->AddChild(StatsBarElement));

	UpdateBackgrounds();

	RootPanel = new EditorPanel("root");

	LoadEditorStateConfig();

	string LayoutFile = GetLayoutConfigPath() + "/lastLayout.k2b";

	if (!std::filesystem::exists(LayoutFile))
	{
		LoadDefaultLayout();
	}
	else
	{
		layout::LoadLayout(RootPanel, LayoutFile, &Panels);
	}

	MainRootPanel = RootPanel;

	FocusedPanel = Viewport::Current;

	SetStatusMainThread("Editor loaded", StatusType::Info);
	input::ShowMouseCursor = true;

	AddMenuBarItem("File",
		{
			DropdownMenu::Option("New", "", Asset("Plus.png")),
			DropdownMenu::Option("Open Project", "", "", [this] {
				Engine::Instance->ShouldQuit = true;
				launcher::EditorLauncher::ReOpenLauncher = true;
			}),
			DropdownMenu::Option("Build Project", "", Asset("Build.png"), []() {
				new BuildWindow();
			}),
#ifdef WINDOWS
			DropdownMenu::Option("Exit", "Alt+F4", Asset("X.png"), []() {
				Engine::Instance->ShouldQuit = true;
			}),
#else
			DropdownMenu::Option("Exit", "", Asset("X.png"), []() {
				Engine::Instance->ShouldQuit = true;
			}),
#endif
		});

	AddMenuBarItem("Edit",
		{
			DropdownMenu::Option("Undo", "Ctrl+Z", Asset("Undo.png"), []() {
				Viewport::Current->UndoLast();
			}),
				//DropdownMenu::Option("Redo", "Ctrl+Y", Asset("Redo.png")),
				DropdownMenu::Option("Settings", "", Asset("Settings.png"), []() {
					new SettingsWindow();
				}),
				DropdownMenu::Option("Project Settings", "", "", []() {
					new ProjectSettingsWindow();
				}),
#ifdef EDITOR_PLUGIN_SUPPORT
				DropdownMenu::Option("Plugins", "", "", []() {
					new PluginManagerWindow();
				}),
#endif
		});

	AddMenuBarItem("Scene",
		{
			DropdownMenu::Option("Save", "Ctrl+Alt+S", Asset("Save.png")),
			//DropdownMenu::Option("Open", "", Asset("Open.png")),
			DropdownMenu::Option("Run", "F5", Asset("Run.png"), []() {
				Viewport::Current->Run();
			}),
			DropdownMenu::Option{
				.Name = "View",
				.SubMenu = Viewport::Current->GetViewDropdown()
			},
		});
	AddMenuBarItem("Window",
		{
			//DropdownMenu::Option("Save layout"),
			//DropdownMenu::Option("Load layout"),
			DropdownMenu::Option{
				.Name = "Panels",
				.SubMenu = GetPanelMenuOptions()
			},
			DropdownMenu::Option{
				.Name = "Reset Window Layout",
				.OnClicked = [this] {
					LoadDefaultLayout();
				}
			},
		});

	AddMenuBarItem("Help",
		{
			DropdownMenu::Option("About", "", Asset("Info.png"), []() {
				new AboutWindow();
			}),
			DropdownMenu::Option{
				.Name = "Editor Files",
				.SubMenu = {
				DropdownMenu::Option("View Log Directory", "", Asset("Open.png"), []() {
					platform::Open("Logs");
				}),
				DropdownMenu::Option("View Config Directory", "", Asset("Open.png"), []() {
					platform::Open(GetEditorConfigPath());
				}),
				DropdownMenu::Option("View Project Editor Files", "", Asset("Open.png"), [this]() {
					platform::Open(GetProjectDataPath());
				}),
			}
			},
		}
	);

	Update();
}

void engine::editor::EditorUI::LoadAssetProvider(AssetListProvider* Provider)
{
	if (this->AssetsProvider)
	{
		this->AssetsProvider->OnModified.Remove(this);
	}

	this->AssetsProvider = Provider;
	Provider->OnModified.Add(this, [this](string File) {
		if (Window::GetActiveWindow()->HasFocus() || (ScriptEditorWindowOpen && ScriptEditorWindow::Current->HasFocus))
		{
			return;
		}

		ExternallyChangedAssets.insert(AssetRef::Convert(File));
	});
}

void engine::editor::EditorUI::OnProjectAssetChanged(AssetRef File)
{
	auto Type = GetAssetTypeForExtension(File.Extension);
	auto Listeners = resource::AssetListeners.find(File.FilePath);
	if (Listeners != resource::AssetListeners.end())
	{
		Listeners->second.Invoke();
	}

	if (Type)
	{
		Type->ReloadAsset(File);
	}
}

std::vector<DropdownMenu::Option> engine::editor::EditorUI::GetPanelMenuOptions()
{
	std::vector<DropdownMenu::Option> Result;

	for (auto& [_, Entry] : this->Panels.Panels)
	{
		if (!Entry.IsVisible)
		{
			continue;
		}

		Result.push_back(DropdownMenu::Option{
			.Name = Entry.Name,
			.OnClicked = [Create = Entry.CreatePanel]() {
				Viewport::Current->AddChild(Create(), EditorPanel::Align::Tabs);
			}
			});
	}

	return Result;
}

engine::editor::EditorUI::~EditorUI()
{
	using namespace subsystem;

	SaveEditorStateConfig();

	VideoSubsystem* VideoSystem = Engine::GetSubsystem<VideoSubsystem>();

	for (auto& i : this->AssetTypes)
	{
		delete i;
	}

	VideoSystem->OnResizedCallbacks.Remove(this);
	delete RootPanel;
	delete MainBackground->GetAbsoluteParent();

	VideoSystem->OnResized();
	Engine::GameHasFocus = true;
	input::ShowMouseCursor = false;
	if (ScriptEditorWindowOpen)
	{
		ScriptEditorWindow::Current->Close();
	}

	Instance = nullptr;

	delete MonospaceFont;
	MonospaceFont = nullptr;
}

#define PANEL_ENTRY(name, type) Panels.RegisterPanel(name, # type, []() {return new type();}, true)
#define PANEL_ENTRY_HIDDEN(name, type) Panels.RegisterPanel(name, # type, []() {return new type();}, false)

void engine::editor::EditorUI::RegisterDefaultPanels()
{
	PANEL_ENTRY_HIDDEN("Viewport", Viewport);
	PANEL_ENTRY("Asset Browser", AssetBrowser);
	PANEL_ENTRY("Class Browser", ClassBrowser);
	PANEL_ENTRY("Console", ConsolePanel);
	PANEL_ENTRY("Scripts", ScriptEditorPanel);
	PANEL_ENTRY("Properties", PropertyPanel);
	PANEL_ENTRY("Object List", ObjectListPanel);
	PANEL_ENTRY("Scene", ScenePanel);
	PANEL_ENTRY("Debugger", DebuggerPanel);
}

string engine::editor::EditorUI::GetLayoutConfigPath()
{
	return GetEditorConfigPath() + "/Layout";
}

engine::string engine::editor::EditorUI::CreateAsset(string Path, string Name, string Extension)
{
	if (*Path.rbegin() != '/')
	{
		Path.push_back('/');
	}

	string FileName = Path + Name;
	string FileNumber = "";
	int32 FileNumberValue = 0;

	while (resource::FileExists(FileName + FileNumber + "." + Extension))
	{
		FileNumber = str::Format(" (%i)", ++FileNumberValue);
	}

	string NewPath = FileName + FileNumber + "." + Extension;

	Instance->AssetsProvider->NewFile(NewPath);

	return NewPath;
}

string engine::editor::EditorUI::CreateDirectory(string Path)
{
	while (!Path.empty() && *Path.rbegin() == '/')
	{
		Path.pop_back();
	}

	string FileName = Path;
	string FileNumber = "";
	int32 FileNumberValue = 0;

	while (resource::FileExists(FileName + FileNumber + "/"))
	{
		FileNumber = str::Format(" (%i)", ++FileNumberValue);
	}

	string NewPath = FileName + FileNumber;

	Instance->AssetsProvider->NewDirectory(NewPath);

	return NewPath;
}

void engine::editor::EditorUI::AddAssetType(EditorAssetType* Type)
{
	this->AssetTypes.push_back(Type);

	auto Types = Type->GetExtensions();

	for (auto& t : Types)
	{
		this->AssetMap.insert({ t, Type });
	}
}

EditorAssetType* engine::editor::EditorUI::GetAssetTypeForExtension(const string& Extensions)
{
	auto Found = AssetMap.find(Extensions);

	if (Found != AssetMap.end())
	{
		return Found->second;
	}

	return nullptr;
}

void engine::editor::EditorUI::UpdateTheme(kui::Window* Target, bool Full, bool IsMainWindow)
{
	Target->Markup.SetGlobal("Color_Text", Theme.Text);
	Target->Markup.SetGlobal("Color_DarkText", Theme.DarkText);
	Target->Markup.SetGlobal("Color_Background", Theme.Background);
	Target->Markup.SetGlobal("Color_DarkBackground", Theme.DarkBackground);
	Target->Markup.SetGlobal("Color_DarkBackground2", Theme.DarkBackground2);
	Target->Markup.SetGlobal("Color_LightBackground", Theme.LightBackground);
	Target->Markup.SetGlobal("Color_DarkBackgroundHighlight", Theme.DarkBackgroundHighlight);
	Target->Markup.SetGlobal("Color_BackgroundHighlight", Theme.BackgroundHighlight);
	Target->Markup.SetGlobal("Color_Highlight1", Theme.Highlight1);
	Target->Markup.SetGlobal("Color_HighlightDark", Theme.HighlightDark);
	Target->Markup.SetGlobal("Color_HighlightText", Theme.HighlightText);
	Target->Markup.SetGlobal("Color_SelectedText", Theme.SelectedText);
	Target->Markup.SetGlobal("Theme_CornerSize", Theme.CornerSize);
	Target->Markup.SetGlobal("Theme_TabAlign", UIBox::Align::Default);
	Target->Markup.SetGetStringFunction(&EditorUI::Asset);

	Target->Colors.ScrollBackgroundColor = Theme.Background;
	Target->Colors.ScrollBackgroundBorderColor = Theme.Background;
	Target->Colors.ScrollBarColor = Theme.DarkText;
	Target->Colors.TextFieldSelection = Theme.SelectedText;
	Target->Colors.TextFieldTextDefaultColor = Theme.Text;
	Target->Colors.KeyboardSelectionColor = Theme.Text;

	UpdateTitleBar(Target, IsMainWindow);

	if (Full && thread::IsMainThread && Instance)
	{
		Instance->Root->SetColor(Theme.DarkBackground);
		Instance->StatusBar->SetColor(Theme.DarkBackground);
		Instance->MenuBar->SetColor(Theme.DarkBackground);

		ForEachPanel<EditorPanel>([](EditorPanel* p) {
			p->OnThemeChanged();
		});

		Instance->RootPanel->ShouldUpdate = true;
		Instance->RootPanel->UpdatePanel();
	}
}

void engine::editor::EditorUI::UpdateTitleBar(kui::Window* Target, bool IsMainWindow)
{
	if (IsMainWindow && Engine::IsPaused)
	{
		if (EditorUI::Instance && EditorUI::Instance->MenuBar)
		{
			EditorUI::Instance->MenuBar->SetBorder(1_px, EditorUI::Theme.Highlight1);
			EditorUI::Instance->MenuBar->SetBorderEdges(true, false, false, false);
		}
		platform::SetWindowTheming(Theme.HighlightDark, Theme.Text, Theme.Highlight1,
			Theme.CornerSize.Value > 0, Target);
	}
	else
	{
		if (IsMainWindow && EditorUI::Instance && EditorUI::Instance->MenuBar)
		{
			EditorUI::Instance->MenuBar->SetBorder(0, EditorUI::Theme.DarkBackground);
		}
		platform::SetWindowTheming(Theme.DarkBackground, Theme.Text, Theme.Highlight1,
			Theme.CornerSize.Value > 0, Target);
	}
}

void engine::editor::EditorUI::Update()
{
	if (DraggedBox)
	{
		if (CurrentDraggedItem.Centered)
			DraggedBox->SetPosition(DraggedBox->GetParentWindow()->Input.MousePosition
				- DraggedBox->GetUsedSize().GetScreen() / 2);
		else
			DraggedBox->SetPosition(DraggedBox->GetParentWindow()->Input.MousePosition
				- Vec2f(0, DraggedBox->GetUsedSize().GetScreen().Y));
		Window::GetActiveWindow()->CurrentCursor = Window::Cursor::Default;

		// Don't hover anything new when dragging something.
		Window::GetActiveWindow()->UI.HoveredBox = nullptr;
		Window::GetActiveWindow()->UI.NewHoveredBox = nullptr;

		if (!input::IsLMBDown || input::IsRMBDown)
		{
			delete DraggedBox;
			DraggedBox = nullptr;
			if (CurrentDraggedItem.IsAsset)
			{
				DroppableBox* DropTo = DroppableBox::GetBoxAtCursor();
				if (DropTo && DropTo->OnDrop)
				{
					DropTo->OnDrop(CurrentDraggedItem);
				}
			}
		}
	}

	AssetsProvider->Update();
	EditorPanel::UpdateAllPanels();
	RootPanel->UpdatePanel();

	if (Window::GetActiveWindow()->HasFocus() && !Engine::IsPaused)
	{
		for (auto& i : this->ExternallyChangedAssets)
		{
			OnProjectAssetChanged(i);
		}
		this->ExternallyChangedAssets.clear();
	}

	if (ScriptsChanged && Window::GetActiveWindow()->HasFocus())
	{
		ScriptsChanged = false;
	}
}

void engine::editor::EditorUI::MaximizePanel(EditorPanel* p)
{
	if (MainRootPanel != RootPanel)
	{
		RestoreMaximizedPanel();
	}

	MainRootPanel = RootPanel;
	RootPanel = p;
	std::swap(p->Parent, OldRootEditorPanel);
	MainRootPanel->ForEachPanel<EditorPanel>([p](EditorPanel* p2) {
		if (p != p2)
		{
			p2->Visible = false;
			if (p2->PanelElement)
			{
				p2->PanelElement->IsVisible = false;
			}
			p2->Update();
		}
	});

	p->Visible = true;
	p->PanelElement->IsVisible = true;
	p->UpdateLayout();
}

void engine::editor::EditorUI::RestoreMaximizedPanel()
{
	if (MainRootPanel == RootPanel)
	{
		return;
	}

	auto p = RootPanel;
	RootPanel = MainRootPanel;
	std::swap(p->Parent, OldRootEditorPanel);
	RootPanel->UpdateLayout();
}

void engine::editor::EditorUI::UpdateBackgrounds()
{
	MainBackground->SetMinSize(Vec2f(
		2,
		2 - UISize::Pixels(StatusBarSize + MenuBarSize).GetScreen().Y));
	MainBackground->GetParent()->UpdateElement();
	MainBackground->GetParent()->UpdateElement();
}

void engine::editor::EditorUI::AddMenuBarItem(string Name, std::vector<DropdownMenu::Option> Options)
{
	auto* btn = new MenuBarButton();
	btn->SetName(Name);

	btn->button->OnClicked = [btn, Options]() {
		new DropdownMenu(Options, btn->GetPosition());
	};
	MenuBar->AddChild(btn);
}

engine::string engine::editor::EditorUI::Asset(const string& Path)
{
	return GetEditorPath() + "/Editor/Assets/" + Path;
}
