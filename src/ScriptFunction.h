#pragma once

// Puts our code in front of a function that the game offers to its scripts.
namespace ScriptFunction
{
	// Returns the answer for the script, or nothing to let the game's function run.
	// a_caller is the script function that made the call, null when there is none.
	using Handler = std::optional<std::int32_t> (*)(const RE::BSScript::StackFrame& a_call, const RE::BSScript::StackFrame* a_caller);

	// Safe to repeat: the game may build its script types anew on a load, and a function still in place is left alone.
	bool TakeOver(const char* a_type, std::string_view a_function, Handler a_handler);
}
