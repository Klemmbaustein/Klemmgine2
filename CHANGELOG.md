# Engine changelog

## Klemmgine 2.0.0-dev4

### Core

- Improve performance of AssetRef type by making it read-only and caching some information.
- UI library code can now see engine asset files.
- Greatly improved performance on UI library.
- Removed dependencies on third party WebSockets code, moved HTTP code into separate library.

### Physics

- Improved how physics layers are handled.

### Graphics

- Added particle system and ParticleComponent class.
- Added instanced rendering system and InstancedMeshComponent class.
- Improved light falloff calculation for specular highlights on point lights.
- Improved ordering of lights, prioritizing nearby ones.

### Script

- Added `engine::serialize::Serializable` interface, which by defaults implements serialization and
  de-serialization using reflection.
- Added `engine::InstancedMeshComponent` class and corresponding functions to load many instances of
  a single 3D mesh.
- Added `engine::ParticleComponent` for displaying particle effects.
- Added `SceneObject.setName()` to set names of objects using scripts.
- Added `Scene.getObjectsByType<T>()` to get a list of Scene objects with a common super class.
- Added some more UI bindings functions:
	- Added `makePopup()` function to turn a UI box into a popup that disappears when it loses focus.
	- Added `UIBox.updateLayout()` function to immediately re-calculate the layout of UI elements.
	- Added `Canvas.sizeToPosition()` to convert a size value into a position value
	  relative to the canvas.
	- Added `UIStackBox` class that stacks multiple elements on top of each other.
- Improved safety of script UI objects being mapped to UI library objects.

### Editor

- Internally add a common ScenePreviewElement UI class to preview scenes in some editor views.
- Improved how the script editor state is saved when closing and re-opening the editor.
- Added support for doc comments in the script language, currently only for functions.
- Added an option to view the editor-generated cache files for a project.
- Added an array visualizer to the script debugger, now each item in an array is displayed.
- Script tabs are automatically ordered instead of always having the order of when they were opened.
- Improved some windowing code to consistently show the system close button in popups when a popup can be closed.
- Changed some dialogs to be resizable.
- Added an options window when importing 3D model files, to configure import settings.
- Added a smooth brush for editing landscape heightmaps.

### Fixes

- Many script language bug fixes.
- Fixed some instances where changing the editor theme would not correctly be applied to some elements.
- Fixed some buggy layout code in the script editor tab switcher that sometimes would add more items to one
  row than another.
- Fixed a rare race condition in script minimap generation code that would cause the editor to crash.
- Fixed a crash when visualizing the bounding box of a 3D model that failed to load.
- Fixed some crashes with drawing landscape.
- Fixed some bugs related to attaching components to other components.

## Klemmgine 2.0.0-dev3

### Core

- Improved Unicode support.
- The engine is now properly long path aware on Windows.

### Graphics

- Updated LandscapeComponent to be properly editable, now loading data from .hmp files instead of placeholder
  procedural meshes.
- Updated LandscapeComponent to use a chunk LOD system to efficiently draw large landscape meshes.
- Added a new console command graphics.shadow_resolution to set the resolution of the shadow maps in pixels.

### Editor

- Added a setting to enable JIT per project.
- Added script debugger including breakpoints. The debugger is available when using the interpreter runtime or
  the JIT runtime only on Windows.
- Added a shader code editor with auto complete and syntax highlighting.
- Script editor performance improvements.
- Made the auto complete prompt show up if the script parser is still parsing in the background while typing.
- Script and asset hot reloading when files are changed externally.
- The engine now reloads assets instantly when they are changed in the editor.
- Improved how different asset types are treated internally.
- Changed the documentation format from JSON to XML. The files are still converted to JSON
  for the editor to load them.
- Optimized code related to the editor window layout.
- The editor now saves settings in `%APPDATA%\Klemmgine 2` on Windows and `$XDG_CONFIG_HOME/Klemmgine 2` on Linux.
  This can be changed to the old behavior in the editor settings under "Editor > Use Global Settings Path".
- Editor panels can be maximized, taking up the entire editor window temporarily.
- Added a setting for mouse sensitivity for the 3D view in the editor.

### Script

- Added the `engine::Icon` attribute, which can be added to SceneObjects to give them a custom icon in the editor.
- Improved JIT compiler performance.

### Fixes

- *Many* fixed crashes, leaks and bugs for the scripting language.
- Fixed a bug where the editor UI would sometimes flicker because of a bad internal window state.
- Fixed inconsistent parsing of scripts with brackets and statements on a single line.
- Fixed the script minimap not showing syntax highlighting for text that is further scrolled down.
- Fixed "Invalid Value" errors appearing when placing ReverbVolumeObjects.
- Fixed some graphical issues occurring on some drivers due to global variables shared between shader sources.
- Fixed issues with VSync on some GPUs.

## Klemmgine 2.0.0-dev2

### Graphics

- Reworked graphics code to no longer call OpenGL directly.
- Optimized OpenGL API calls for a slight performance increase.

### Editor

- Script editor improvements:
	- Added file search, using Ctrl+F.
	- Added keyboard tab switcher, accessed using Ctrl+Tab, which can be navigated using arrow keys.
	- Improved the controls of auto complete results.
	- Added a shortcut to close the selected tab, Ctrl+W.
- Added support for editing scripts externally, reloading scripts automatically when changes occur.

### Fixes

- Fixed many script language bugs.
- Fixed syntax highlighting in the script minimap appearing incomplete sometimes.
- Fixed many engine bugs and crashes.
- Fixed incorrect shadow bias calculation.

## Klemmgine 2.0.0-dev1

### General

- Added the `SceneManage` class, which controls the logic of a scene itself.
- Added logging to files. Always enabled in the editor. For non-editor builds writing log files is enabled with `-writeLogs`.
- Added code analysis using MSVC's /analyze flag.
- Object reflection system now works for more classes than just SceneObjects.

### Graphics

- Added point lights, `LightObject` object class and `LightComponent`.
- Moved all graphics members from the `Scene` class into it's own `GraphicsScene` class.
- Added frustum culling using a dynamically calculated bounding volume hierarchy.
- Changed `ObjectComponents` to only recalculate their world transform if necessary.
- Added `#unlit` shader preprocessor directive that skips sending shading information to the
  shader to save performance.
- Optimized passing shadow information to the same shader repeatedly.
- Added `BillboardComponent`.
- Split native `Scene` class into `Scene` and `GraphicsScene` to separate rendering logic.
- Fixed rendering bugs with ambient occlusion.
- Fixed rendering bugs with shadows.

### Editor

- Added floating Scripts panel.
- Added horizontal script tabs.
- Improvements to how keyboard shortcuts are handled.
- Added in editor tooltips for script classes.
- Added more object icons and changed some icons to not look like radio buttons when they don't function like one.
- Added WIP option to launch the game in a separate process.
- The editor binary can now launch the engine without the editor subsystem, using the `-noEditor` launch argument.
- Added options for clearing the console or doing it automatically when a game starts.
- Added default cube and plane meshes as models for selection.
- Added a prompt for a file name when creating assets instead of always creating an asset with a default name.
- List embedded shaders as options for selecting a shader in materials.
- Fixed scene camera starting at 0,0,2 instead of 0,2,0.
- Added an option to show bounding box of models in the model editor.
- Improved how "Open in file explorer" option opens the folder on windows.
- Show the "Open in file explorer" option consistently in the tree view.

### Script

- Added new script functions:
	- Bindings for newly added `LightComponent`, `SoundComponent` and `BillboardComponent`.
	- Added `engine::assets` module, currently only for basic model data reading.
	- Added `engine::serialize` module, containing functions for reading and writing Text, Binary and JSON files
	  using the engine's serialization functions.
	- Added `engine::sound` module, containing functions for playing sounds with a sound context.
	- Added the `engine::Transform` class, equivalent to the native `Transform` class, storing a 4x4 matrix.
	- Added methods to `engine::Scene`:
		- `getObjectByName<T>()`:
			- Searches for an object with type T and the given name.
		- `getSoundContext()`
			- Gets the scene's sound context.
	- Added `engine::isPlaying()`.
	- Added `virtual SceneObject.onBeginPlay()` which is called after `begin()`, when the game is playing.
	- Added methods to `engine::CameraComponent`:
		- `screenToWorldDirection()`: Converts screen coordinates into a 3D vector pointing in the matching direction
		  in 3D space from that camera's perspective.
		- `worldPositionToScreen()`: Converts world coordinates to screen coordinates from that camera's perspective.

- Reworked existing script functions:
	- `engine::input::isKeyDown()` is now split into 3 functions:
		- `isKeyDown()` returns true if the key was pressed this frame.
		- `isKeyHeld()` returns true if the key is currently pressed.
		- `isKeyUp()` returns true if the key was released this frame.
- Experimental support for just-in-time compilation, enabled with the `-useJIT` launch argument.

### Sound

- Added sound. Currently only WAV files are supported for playback.
- Added reverb volumes.
- Sounds can either be loaded using a SoundComponent, or played directly using playSound() and playSoundAt().

### Debugging

- Added debug rendering features internally.

### Fixes

- Fixed the engine trying to load plugins from the wrong path when using the editor.
- Fixed the editor theme sometimes being reloaded incorrectly.
- Fixed "Cannot add an item of type '' into the scene" notification appearing when it shouldn't.
- Fixed CLRF/LF issues when trying to read JSON files.
- Fixed many script bugs and crashes.
- Fixed `rpath` issues on Linux, so executables will now use the shared library files included with the engine by default.
- Updated UI library to a newer version, fixing issues with rendering, scrolling and text input/selection.
- Fixed crashes appearing when reloading scripts.
- Fixed multiple crashes appearing when pressing "Open Project" in the editor after a project is already
  loaded and opening another one.
- Fixed a rare crash on windows when closing a main window.
- Fixed script constructors being able to be called when they shouldn't be.

## Klemmgine 2.0.0-dev0

First development release.