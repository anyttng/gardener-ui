#include "ScriptFunction.h"

namespace
{
	using RE::BSFixedString;
	using RE::BSTSmartPointer;
	using RE::BSScript::ErrorLogger;
	using RE::BSScript::IFunction;
	using RE::BSScript::Stack;
	using RE::BSScript::StackFrame;
	using RE::BSScript::TypeInfo;
	using RE::BSScript::Internal::VirtualMachine;

	class Front final : public IFunction
	{
	public:
		Front(BSTSmartPointer<IFunction> a_original, ScriptFunction::Handler a_handler) :
			original(std::move(a_original)), handler(a_handler)
		{}

		const BSFixedString& GetName() const override { return original->GetName(); }
		const BSFixedString& GetObjectTypeName() const override { return original->GetObjectTypeName(); }
		const BSFixedString& GetStateName() const override { return original->GetStateName(); }
		TypeInfo             GetReturnType() const override { return original->GetReturnType(); }
		std::uint32_t        GetParamCount() const override { return original->GetParamCount(); }
		void                 GetParam(std::uint32_t a_index, BSFixedString& a_name, TypeInfo& a_type) const override { original->GetParam(a_index, a_name, a_type); }
		std::uint32_t        GetStackFrameSize() const override { return original->GetStackFrameSize(); }
		bool                 GetIsNative() const override { return original->GetIsNative(); }
		bool                 GetIsStatic() const override { return original->GetIsStatic(); }
		bool                 GetIsEmpty() const override { return original->GetIsEmpty(); }
		FunctionType         GetFunctionType() const override { return original->GetFunctionType(); }
		std::uint32_t        GetUserFlags() const override { return original->GetUserFlags(); }
		const BSFixedString& GetDocString() const override { return original->GetDocString(); }
		void                 InsertLocals(StackFrame* a_frame) override { original->InsertLocals(a_frame); }
		const BSFixedString& GetSourceFilename() const override { return original->GetSourceFilename(); }
		bool                 TranslateIPToLineNumber(std::uint32_t a_pointer, std::uint32_t& a_line) const override { return original->TranslateIPToLineNumber(a_pointer, a_line); }
		bool                 GetVarNameForStackIndex(std::uint32_t a_index, BSFixedString& a_name) const override { return original->GetVarNameForStackIndex(a_index, a_name); }
		bool                 CanBeCalledFromTasklets() const override { return original->CanBeCalledFromTasklets(); }
		void                 SetCallableFromTasklets(bool a_callable) override { original->SetCallableFromTasklets(a_callable); }

		CallResult Call(const BSTSmartPointer<Stack>& a_stack, ErrorLogger* a_logger, VirtualMachine* a_vm, bool a_fromTasklets) override
		{
			const auto* const call = a_stack->top;
			const auto        answer = call ? handler(*call, call->previousFrame) : std::nullopt;
			if (!answer) {
				return original->Call(a_stack, a_logger, a_vm, a_fromTasklets);
			}
			a_stack->returnValue.SetSInt(*answer);
			return CallResult::kCompleted;
		}

	private:
		BSTSmartPointer<IFunction> original;
		ScriptFunction::Handler    handler;
	};
}

bool ScriptFunction::TakeOver(const char* a_type, std::string_view a_function, Handler a_handler)
{
	static std::vector<BSTSmartPointer<IFunction>> fronts;

	BSTSmartPointer<RE::BSScript::ObjectTypeInfo> type;
	if (auto* const vm = VirtualMachine::GetSingleton(); !vm || !vm->GetScriptObjectType1(a_type, type) || !type) {
		SKSE::log::error("the script type {} is not loaded", a_type);
		return false;
	}

	auto* const functions = type->GetMemberFuncIter();
	for (std::uint32_t i = 0; i < type->GetNumMemberFuncs(); ++i) {
		auto& function = functions[i].func;
		if (!function || a_function != function->GetName().c_str()) {
			continue;
		}
		if (!std::ranges::contains(fronts, function)) {
			function = fronts.emplace_back(new Front(function, a_handler));
			SKSE::log::info("took over {}.{}", a_type, a_function);
		}
		return true;
	}
	SKSE::log::error("the script function {}.{} is missing", a_type, a_function);
	return false;
}
