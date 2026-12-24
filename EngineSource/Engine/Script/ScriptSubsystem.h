#pragma once
#include <Engine/Subsystem/Subsystem.h>
#include <list>
#include "UI/ParseUI.h"
#include "EngineModules.h"
#include "kui/DynamicMarkup.h"
#include <Engine/Destructible.h>
#include <Engine/Objects/Reflection/ObjectReflection.h>
#include <map>

namespace ds
{
	class InterpretContext;
	class LanguageRuntime;
	class DebugState;
	struct LanguageContext;
	struct BytecodeStream;
	struct RuntimeClass;
}

namespace engine::script
{
	struct WaitTask
	{
		ds::RuntimeClass* TaskObject;
		float Time = 0;
	};

	/**
	 * @brief
	 * The subsystem managing the scripting language features.
	 */
	class ScriptSubsystem : public subsystem::Subsystem
	{
	public:

		/// Language runtime, running the compiled bytecode
		ds::LanguageRuntime* Runtime = nullptr;
		/// Language context, holding the loaded script modules.
		ds::LanguageContext* ScriptLanguage = nullptr;

		/// The currently loaded script instructions
		ds::BytecodeStream* ScriptInstructions = nullptr;

		/// A list of tasks that are waiting for a timer to expire. (like an `await wait(1.0)` call)
		std::list<WaitTask> WaitTasks;

		ScriptSubsystem();
		virtual ~ScriptSubsystem() override;

		virtual void RegisterCommands(ConsoleSubsystem* System) override;

		virtual void Update() override;

		/// Holds script type IDs of various engine types for use with runtime type detection.
		EngineModuleData ScriptEngine;

		bool IsOnBreakpoint = false;
		bool StopAfterBreakpoint = false;

		/// The currently active script subsystem.
		static ScriptSubsystem* Instance;

		/// All script types that derive from engine::ScriptObject mapped to their engine object type IDs
		std::map<uint32, ObjectTypeID> ScriptObjectIds;

		/// The last UI parse data and class mappings.
		ui::UIParseData UIData;

		/// The dynamic markup context to load KlemmUI markup code with.
		kui::markup::DynamicMarkupContext UIContext;

		/**
		 * @brief
		 * Recompiles all scripts and reloads all active script objects.
		 *
		 * Compilation errors are logged to the console.
		 *
		 * @return
		 * True if no errors occurred, false if something went wrong (like a script compile error)
		 */
		bool Reload();

		void ClearTasks();

		void RegisterClassForObject(Destructible* Object, ds::RuntimeClass* Class, bool Destruct = true);
		template<typename T>
		void RemoveRegisteredObject(ds::RuntimeClass* Class, T* obj)
		{
			ScriptObjectMappings.erase(obj);
			obj->OnDestroyedEvent.Remove(Class);
		}

		template<typename T>
		ds::RuntimeClass* GetClassFromObject(T* Object, ds::RuntimeFunction* vTable, bool Create = true)
		{
			auto found = ScriptObjectMappings.find(Object);

			if (found != ScriptObjectMappings.end())
			{
				found->second->addRef();
				return found->second;
			}

			if (!Create)
			{
				return nullptr;
			}

			ds::ClassRef<T*> NewObject = ds::RuntimeClass::allocateClass(sizeof(T*),
				0, vTable);
			NewObject.getValue() = dynamic_cast<T*>(Object);
			NewObject.classPtr->addRef();
			RegisterClassForObject(Object, NewObject.classPtr);
			return NewObject.classPtr;
		}

		/// Maps all objects to their script language representation. This might be a user-defined class for an
		/// object defined in the scripts or
		std::map<Destructible*, ds::RuntimeClass*> ScriptObjectMappings;
		std::map<void*, ds::RuntimeClass*> UIObjectMappings;

		Event<> BeginHotReloadEvent;
		Event<> EndHotReloadEvent;
		Event<> ReInitializeAfterHotReloadEvent;

		void ReloadRuntime();
		void InitializeBreakpointHandler();

		std::vector<std::pair<ds::DebugLine, std::string>> BreakpointLines;
		void AddBreakpoint(string File, size_t Line);
		void RemoveBreakpoint(string File, size_t Line);
		std::map<string, std::set<size_t>> Breakpoints;
		ds::DebugState* CurrentBreakpointState = nullptr;

	private:
		void ApplyScriptCommands(ConsoleSubsystem* ConsoleSystem);
		std::set<string> OldCommands;
		void ApplyBreakpoint(string File, size_t Line);

		bool DoingHotReload = false;
		void ReloadDynamicUIContext();
	};
}