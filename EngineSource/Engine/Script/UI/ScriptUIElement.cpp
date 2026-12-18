#include "ScriptUIElement.h"
#include <Engine/Script/ScriptSubsystem.h>
#include <ds/interpreter.hpp>

engine::script::ui::ScriptUIElement::ScriptUIElement(ds::RuntimeClass* ScriptObject)
{
	this->ScriptObject = ScriptObject;
	this->ScriptObject->addRef();

	auto Scripts = ScriptSubsystem::Instance;

	Load(&Scripts->UIContext, Scripts->UIData.ClassIdMappings.at(ScriptObject->type));
	Scripts->UIObjectMappings[this] = ScriptObject;
}

engine::script::ui::ScriptUIElement::~ScriptUIElement()
{
	auto Scripts = ScriptSubsystem::Instance;
	Scripts->UIObjectMappings.erase(this);
	*reinterpret_cast<ScriptUIElement**>(ScriptObject->getBody()) = nullptr;
	Scripts->Runtime->baseContext->destruct(ScriptObject);
}

void engine::script::ui::ScriptUIElement::Tick()
{
	kui::markup::UIDynMarkupBox::Tick();
	auto Scripts = ScriptSubsystem::Instance;

	(void)Scripts->Runtime->baseContext->callVirtualMethodVoid(ScriptObject, 1);
}
