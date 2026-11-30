#include "lowering.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace mslc {

namespace {

	ExpressionPtr cloneExpression(const Expression& from) {
		auto to = std::make_unique<Expression>();
		to->kind = from.kind;
		to->intValue = from.intValue;
		to->intKind = from.intKind;
		to->floatValue = from.floatValue;
		to->enumName = from.enumName;
		to->floatIsHalf = from.floatIsHalf;
		to->boolValue = from.boolValue;
		to->isSizeof = from.isSizeof;
		to->name = from.name;
		to->memberName = from.memberName;
		to->isDereference = from.isDereference;
		to->isArrow = from.isArrow;
		to->besideStdlib = from.besideStdlib;
		to->overloadNames = from.overloadNames;
		to->unqualifiedCall = from.unqualifiedCall;
		to->fileScope = from.fileScope;
		to->hasTemplateArguments = from.hasTemplateArguments;
		to->templateArguments = from.templateArguments;
		to->templateDependent = from.templateDependent;
		to->namesConcreteStruct = from.namesConcreteStruct;
		to->binaryOperator = from.binaryOperator;
		to->compoundOperator = from.compoundOperator;
		to->unaryOperator = from.unaryOperator;
		to->constructType = from.constructType;
		to->line = from.line;
		to->height = from.height;
		if (from.left) {
			to->left = cloneExpression(*from.left);
		}
		if (from.right) {
			to->right = cloneExpression(*from.right);
		}
		for (const ExpressionPtr& argument: from.arguments) {
			to->arguments.push_back(cloneExpression(*argument));
		}
		for (const InitializerElement& element: from.elements) {
			to->elements.push_back({ element.fieldName, cloneExpression(*element.value) });
		}
		return to;
	}

	ExpressionPtr identifier(const std::string& name, size_t line) {
		auto expression = std::make_unique<Expression>();
		expression->kind = ExpressionKind::Identifier;
		expression->name = name;
		expression->line = line;
		return expression;
	}

	bool isAddressOf(const Expression& expression) {
		return expression.kind == ExpressionKind::Unary && expression.unaryOperator == UnaryOperator::AddressOf;
	}

	bool isLiteralZero(const Expression& expression) {
		return expression.kind == ExpressionKind::IntLiteral && expression.intValue == 0 && !expression.isSizeof;
	}

	std::string at(size_t line) {
		return line ? " (line " + std::to_string(line) + ")" : "";
	}

	// Every function with parameters to rewrite: the entry points and the helpers, prototypes included, so a
	// prototype and its definition keep one signature.
	void forEachFunction(TranslationUnit& unit, const std::function<void(FunctionDecl&)>& visit) {
		for (FunctionDecl& function: unit.functions) {
			visit(function);
		}
		for (FunctionDecl& function: unit.helpers) {
			visit(function);
		}
	}

	// The expression slots of one statement, its nested statements included, in source order.
	void forEachExpression(Statement& statement, const std::function<void(ExpressionPtr&)>& visit) {
		for (ExpressionPtr* slot: { &statement.expression, &statement.forCondition, &statement.forIncrement,
			&statement.whileCondition }) {
			if (*slot) {
				visit(*slot);
			}
		}
		for (std::optional<VariableDeclaration>* declaration: { &statement.declaration, &statement.forInitializer }) {
			if (*declaration && (*declaration)->initializer) {
				visit((*declaration)->initializer);
			}
		}
		for (StatementPtr& child: statement.children) {
			forEachExpression(*child, visit);
		}
		for (StatementPtr* branch: { &statement.thenBranch, &statement.elseBranch, &statement.forBody,
			&statement.whileBody }) {
			if (*branch) {
				forEachExpression(**branch, visit);
			}
		}
		for (StatementPtr& child: statement.switchPreamble) {
			forEachExpression(*child, visit);
		}
		for (SwitchCase& switchCase: statement.switchCases) {
			for (StatementPtr& child: switchCase.body) {
				forEachExpression(*child, visit);
			}
		}
	}

	// The helpers a call by this name and argument count can reach: every helper of the name (or of the
	// names an unqualified lookup found) with that many parameters.
	std::vector<FunctionDecl*> calleesOf(TranslationUnit& unit, const Expression& call) {
		std::vector<FunctionDecl*> found;
		if (call.kind != ExpressionKind::Call || !call.left || call.left->kind != ExpressionKind::Identifier) {
			return found;
		}
		std::set<std::string> names { call.left->name };
		names.insert(call.left->overloadNames.begin(), call.left->overloadNames.end());
		for (FunctionDecl& helper: unit.helpers) {
			if (names.count(helper.name) && helper.parameters.size() == call.arguments.size()) {
				found.push_back(&helper);
			}
		}
		return found;
	}

	//
	// Structs with a pointer member, held by value
	//

	// A struct with a pointer, texture or sampler member and no field that crosses a stage boundary, which
	// the emitter's own diagnostics are about.
	bool isCarrier(const StructDecl& decl) {
		bool pointer = false;
		for (const StructField& field: decl.fields) {
			const FieldAttributes& attributes = field.attributes;
			if (attributes.position || attributes.attributeIndex || attributes.interpolation != Interpolation::None
				|| attributes.colorIndex || attributes.depthMode || attributes.sampleMask || attributes.pointSize
				|| attributes.userName || attributes.functionConstant) {
				return false;
			}
			pointer = pointer || field.type.isPointer || field.type.resource != ResourceKind::None;
		}
		return pointer;
	}

	// A by-value use of a carrier: not a pointer to one, an array of them or a reference.
	const StructDecl* carrierOf(const TranslationUnit& unit, const Type& type,
		const std::map<std::string, const StructDecl*>& carriers) {
		(void)unit;
		if (type.isPointer || type.arrayLength || type.namedType.empty()) {
			return nullptr;
		}
		const auto found = carriers.find(type.namedType);
		return found == carriers.end() ? nullptr : found->second;
	}

	// What a carrier holds, for a diagnostic.
	std::string holds(const StructDecl& decl) {
		for (const StructField& field: decl.fields) {
			if (field.type.isPointer) {
				return "a pointer";
			}
		}
		return "a texture or sampler";
	}

	// What a name of a carrier stands for: one expression per member, in declaration order.
	struct Members {
		const StructDecl* decl = nullptr;
		std::vector<const Expression*> values;
		// The names the values read as pointers (not &x), which must keep their meaning while this is in
		// use: neither shadowed nor assigned.
		std::set<std::string> readNames;
		std::set<std::string> addressedNames;
	};

	class CarrierRewriter {
	public:
		CarrierRewriter(TranslationUnit& unit, const std::map<std::string, const StructDecl*>& carriers)
			: _unit(unit), _carriers(carriers) {}

		void rewrite(FunctionDecl& function) {
			_function = &function;
			_scopes.clear();
			_scopes.emplace_back();
			_owned.clear();

			std::vector<Parameter> parameters;
			for (Parameter& parameter: function.parameters) {
				// A reference (a buffer of the struct, on an entry point) and an entry point's own parameter
				// are left to the emitter, as is every use of the struct this does not rewrite.
				const StructDecl* decl = parameter.isReference || !function.isHelper() ? nullptr
					: carrierOf(_unit, parameter.type, _carriers);
				if (!decl) {
					parameters.push_back(std::move(parameter));
					continue;
				}
				auto members = std::make_shared<Members>();
				members->decl = decl;
				for (const StructField& field: decl->fields) {
					if (field.type.arrayLength && !field.type.isPointer) {
						throw CompileError("the struct \"" + decl->name + "\" holds " + holds(*decl) + " and the array \""
							+ field.name + "\"; mslc passes such a struct to a helper member by member, and an "
							"array member is not one parameter");
					}
					Parameter split;
					split.type = field.type;
					split.name = parameter.name.empty() ? std::string() : parameter.name + "." + field.name;
					parameters.push_back(split);
					_owned.push_back(identifier(split.name, function.line));
					members->values.push_back(_owned.back().get());
				}
				if (!parameter.name.empty()) {
					_scopes.back()[parameter.name] = members;
				}
			}
			function.parameters = std::move(parameters);

			if (function.body) {
				rewriteStatement(*function.body);
			}
			_function = nullptr;
		}

	private:
		TranslationUnit& _unit;
		const std::map<std::string, const StructDecl*>& _carriers;
		FunctionDecl* _function = nullptr;
		// A name maps to what it stands for, or to null where a declaration of something else hides it.
		std::vector<std::map<std::string, std::shared_ptr<Members>>> _scopes;
		std::vector<ExpressionPtr> _owned;

		std::shared_ptr<Members> lookup(const std::string& name) const {
			for (auto scope = _scopes.rbegin(); scope != _scopes.rend(); ++scope) {
				const auto found = scope->find(name);
				if (found != scope->end()) {
					return found->second;
				}
			}
			return nullptr;
		}

		// Whether a name some live carrier reads (or takes the address of, for a declaration) is about to
		// change meaning.
		void requireStable(const std::string& name, bool declaration, size_t line) const {
			for (const auto& scope: _scopes) {
				for (const auto& [carrier, members]: scope) {
					if (!members) {
						continue;
					}
					if (members->readNames.count(name) || (declaration && members->addressedNames.count(name))) {
						throw CompileError("\"" + name + "\" is " + (declaration ? "declared again" : "assigned")
							+ " while \"" + carrier + "\" of the struct \"" + members->decl->name + "\" holds it"
							+ at(line) + "; mslc reads such a struct's members as the names it was built from");
					}
				}
			}
		}

		void rewriteStatement(Statement& statement) {
			const bool scoped = statement.kind == StatementKind::Compound || statement.kind == StatementKind::For
				|| statement.kind == StatementKind::If || statement.kind == StatementKind::While
				|| statement.kind == StatementKind::Switch;
			if (scoped) {
				_scopes.emplace_back();
			}

			if (statement.forInitializer) {
				declare(*statement.forInitializer, statement.line, nullptr);
			}
			for (ExpressionPtr* slot: { &statement.expression, &statement.forCondition, &statement.forIncrement,
				&statement.whileCondition }) {
				if (*slot) {
					rewriteExpression(*slot);
				}
			}
			if (statement.declaration) {
				bool remove = false;
				declare(*statement.declaration, statement.line, &remove);
				if (remove) {
					// The local stands for its members' expressions, so it declares nothing.
					statement.kind = StatementKind::Compound;
					statement.declaration.reset();
					statement.children.clear();
				}
			}
			for (StatementPtr& child: statement.children) {
				rewriteStatement(*child);
			}
			for (StatementPtr* branch: { &statement.thenBranch, &statement.elseBranch, &statement.forBody,
				&statement.whileBody }) {
				if (*branch) {
					_scopes.emplace_back();
					rewriteStatement(**branch);
					_scopes.pop_back();
				}
			}
			for (StatementPtr& child: statement.switchPreamble) {
				rewriteStatement(*child);
			}
			for (SwitchCase& switchCase: statement.switchCases) {
				for (StatementPtr& child: switchCase.body) {
					rewriteStatement(*child);
				}
			}

			if (scoped) {
				_scopes.pop_back();
			}
		}

		// Which member each element of a braced list gives, when the list gives every member once, by name
		// or in order; empty otherwise.
		static std::vector<ExpressionPtr*> givenMembers(const StructDecl& decl, Expression& list) {
			std::vector<ExpressionPtr*> given(decl.fields.size(), nullptr);
			size_t next = 0;
			for (InitializerElement& element: list.elements) {
				size_t index = next;
				if (!element.fieldName.empty()) {
					index = decl.fields.size();
					for (size_t i = 0; i < decl.fields.size(); ++i) {
						if (decl.fields[i].name == element.fieldName) {
							index = i;
						}
					}
				}
				if (index >= decl.fields.size() || given[index]) {
					return {};
				}
				given[index] = &element.value;
				next = index + 1;
			}
			for (ExpressionPtr* value: given) {
				if (!value) {
					return {};
				}
			}
			return given;
		}

		// A value that means the same wherever a member it gives is read: a name, the address of one, or a
		// member of another such struct, which is one of those.
		bool restatable(const Expression& value) const {
			if (value.kind == ExpressionKind::Identifier) {
				return !value.fileScope && !lookup(value.name);
			}
			if (isAddressOf(value)) {
				return value.left->kind == ExpressionKind::Identifier && !value.left->fileScope
					&& !lookup(value.left->name);
			}
			return value.kind == ExpressionKind::Member && !value.isArrow
				&& value.left->kind == ExpressionKind::Identifier && lookup(value.left->name);
		}

		// A local of a carrier stands for its members' expressions when it is a thread local built from a
		// braced list of restatable values, or a copy of another one. Any other local of one is left as it
		// is, and the emitter refuses it as it refuses any value of such a struct.
		void declare(VariableDeclaration& declaration, size_t line, bool* remove) {
			const StructDecl* decl = declaration.isReference ? nullptr
				: carrierOf(_unit, declaration.type, _carriers);
			std::shared_ptr<Members> source;
			std::vector<ExpressionPtr*> given;
			if (decl && remove && declaration.initializer
				&& (declaration.type.addressSpace == AddressSpace::None
					|| declaration.type.addressSpace == AddressSpace::Thread)) {
				Expression& initializer = *declaration.initializer;
				if (initializer.kind == ExpressionKind::Identifier) {
					source = lookup(initializer.name);
					if (source && source->decl != decl) {
						source = nullptr;
					}
				} else if (initializer.kind == ExpressionKind::InitList
					&& (!initializer.constructType || initializer.constructType->namedType == decl->name)) {
					given = givenMembers(*decl, initializer);
					for (ExpressionPtr* value: given) {
						if (!restatable(**value)) {
							given.clear();
							break;
						}
					}
				}
			}

			if (!source && given.empty()) {
				if (declaration.initializer) {
					rewriteExpression(declaration.initializer);
				}
				requireStable(declaration.name, true, line);
				_scopes.back()[declaration.name] = nullptr;
				return;
			}

			requireStable(declaration.name, true, line);
			auto members = std::make_shared<Members>();
			if (source) {
				*members = *source;
			} else {
				members->decl = decl;
				for (ExpressionPtr* slot: given) {
					ExpressionPtr& value = *slot;
					rewriteExpression(value);
					if (value->kind == ExpressionKind::Identifier) {
						members->readNames.insert(value->name);
					} else {
						// &x; a member of another carrier was rewritten to one of the two forms.
						members->addressedNames.insert(value->left->name);
					}
					_owned.push_back(std::move(value));
					members->values.push_back(_owned.back().get());
				}
			}
			_scopes.back()[declaration.name] = members;
			*remove = true;
		}

		ExpressionPtr memberValue(const Members& members, const std::string& name, const std::string& field,
			size_t line) const {
			for (size_t i = 0; i < members.decl->fields.size(); ++i) {
				if (members.decl->fields[i].name == field) {
					ExpressionPtr value = cloneExpression(*members.values[i]);
					value->line = line;
					return value;
				}
			}
			throw CompileError("\"" + name + "\" of the struct \"" + members.decl->name + "\" has no member \""
				+ field + "\"" + at(line));
		}

		void rewriteExpression(ExpressionPtr& slot) {
			Expression& expression = *slot;

			if (expression.kind == ExpressionKind::Member && !expression.isArrow
				&& expression.left->kind == ExpressionKind::Identifier) {
				if (const std::shared_ptr<Members> members = lookup(expression.left->name)) {
					slot = memberValue(*members, expression.left->name, expression.memberName, expression.line);
					return;
				}
			}

			if (expression.kind == ExpressionKind::Identifier) {
				if (const std::shared_ptr<Members> members = lookup(expression.name)) {
					throw CompileError("\"" + expression.name + "\" of the struct \"" + members->decl->name + "\", which "
						"holds " + holds(*members->decl) + ", is used as a whole value" + at(expression.line) + "; mslc lowers such a "
						"struct only where a member is read or it is passed to a helper");
				}
				return;
			}

			if ((expression.kind == ExpressionKind::Assign
					|| (expression.kind == ExpressionKind::Unary
						&& (expression.unaryOperator == UnaryOperator::PreIncrement
							|| expression.unaryOperator == UnaryOperator::PreDecrement
							|| expression.unaryOperator == UnaryOperator::PostIncrement
							|| expression.unaryOperator == UnaryOperator::PostDecrement)))
				&& expression.left && expression.left->kind == ExpressionKind::Identifier) {
				requireStable(expression.left->name, false, expression.line);
			}

			if (expression.kind == ExpressionKind::Call) {
				std::vector<ExpressionPtr> arguments;
				for (size_t i = 0; i < expression.arguments.size(); ++i) {
					ExpressionPtr& argument = expression.arguments[i];
					const std::shared_ptr<Members> members = argument->kind == ExpressionKind::Identifier
						? lookup(argument->name) : nullptr;
					if (!members) {
						rewriteExpression(argument);
						arguments.push_back(std::move(argument));
						continue;
					}
					const std::vector<FunctionDecl*> callees = calleesOf(_unit, expression);
					const bool takes = !callees.empty() && std::all_of(callees.begin(), callees.end(),
						[&](const FunctionDecl* callee) {
							const Parameter& parameter = callee->parameters[i];
							return !parameter.isReference && !parameter.type.isPointer && !parameter.type.arrayLength
								&& parameter.type.namedType == members->decl->name;
						});
					if (!takes) {
						throw CompileError("\"" + argument->name + "\" of the struct \"" + members->decl->name
							+ "\", which holds " + holds(*members->decl) + ", is passed to something other than a helper's parameter of "
							"that struct" + at(expression.line) + "; mslc passes such a struct member by member");
					}
					for (size_t k = 0; k < members->decl->fields.size(); ++k) {
						arguments.push_back(memberValue(*members, argument->name, members->decl->fields[k].name,
							argument->line));
					}
				}
				expression.arguments = std::move(arguments);
				// The callee's own name is not a value.
				if (expression.left && expression.left->kind != ExpressionKind::Identifier) {
					rewriteExpression(expression.left);
				}
				return;
			}

			if (expression.left) {
				rewriteExpression(expression.left);
			}
			if (expression.right) {
				rewriteExpression(expression.right);
			}
			for (ExpressionPtr& argument: expression.arguments) {
				rewriteExpression(argument);
			}
			for (InitializerElement& element: expression.elements) {
				rewriteExpression(element.value);
			}
		}
	};

	void lowerCarriers(TranslationUnit& unit) {
		std::map<std::string, const StructDecl*> carriers;
		for (const StructDecl& decl: unit.structs) {
			if (isCarrier(decl)) {
				carriers.emplace(decl.name, &decl);
			}
		}
		if (carriers.empty()) {
			return;
		}

		// A helper's parameters change first, so a call's callees are matched by the parameter they had.
		// The rewriter looks the callees up by the struct's name, and a split parameter has its member's
		// type, so the matching runs against the declarations as they were: every helper is rewritten after
		// every body that calls it was. Two passes keep that simple: bodies first, signatures after.
		std::vector<std::vector<Parameter>> original;
		for (FunctionDecl& helper: unit.helpers) {
			std::vector<Parameter> copy;
			for (const Parameter& parameter: helper.parameters) {
				copy.push_back(parameter);
			}
			original.push_back(std::move(copy));
		}

		CarrierRewriter rewriter(unit, carriers);
		std::vector<std::vector<Parameter>> rewritten;
		for (FunctionDecl& function: unit.functions) {
			rewriter.rewrite(function);
		}
		for (size_t i = 0; i < unit.helpers.size(); ++i) {
			rewriter.rewrite(unit.helpers[i]);
			rewritten.push_back(unit.helpers[i].parameters);
			unit.helpers[i].parameters = original[i];
		}
		for (size_t i = 0; i < unit.helpers.size(); ++i) {
			unit.helpers[i].parameters = std::move(rewritten[i]);
		}
	}

	//
	// Device and constant pointers to array<T, N>
	//

	bool isArrayPointer(const Type& type) {
		return type.isPointer && type.isStdArray && type.arrayLength
			&& (type.addressSpace == AddressSpace::Device || type.addressSpace == AddressSpace::Constant);
	}

	void lowerArrayPointers(TranslationUnit& unit) {
		forEachFunction(unit, [&](FunctionDecl& function) {
			std::set<std::string> names;
			for (Parameter& parameter: function.parameters) {
				if (!isArrayPointer(parameter.type)) {
					continue;
				}
				if (!parameter.type.innerArrayLengths.empty()) {
					throw CompileError("parameter \"" + parameter.name + "\" of \"" + function.name + "\" points at an "
						"array of arrays, which is not lowered");
				}
				if (parameter.isReference) {
					throw CompileError("parameter \"" + parameter.name + "\" of \"" + function.name + "\" is a reference "
						"to a pointer to array<T, N>, which is not lowered");
				}
				parameter.type.arrayLength.reset();
				parameter.type.isStdArray = false;
				if (!parameter.name.empty()) {
					names.insert(parameter.name);
				}
			}
			if (names.empty() || !function.body) {
				return;
			}

			const auto refused = [&](const std::string& name, size_t line) {
				return CompileError("\"" + name + "\" of \"" + function.name + "\" points at an array<T, N>, and mslc "
					"lowers such a pointer where it is indexed as (*p)[i] or p[0][i], or passed whole to a helper"
					+ at(line));
			};
			std::function<void(ExpressionPtr&)> rewrite = [&](ExpressionPtr& slot) {
				Expression& expression = *slot;
				// (*p)[k] and p[0][k] are p[k], an element of the one array p points at.
				if (expression.kind == ExpressionKind::Index && expression.arguments.size() == 1
					&& expression.left->kind == ExpressionKind::Index && expression.left->arguments.size() == 1
					&& expression.left->left->kind == ExpressionKind::Identifier
					&& names.count(expression.left->left->name) && isLiteralZero(*expression.left->arguments[0])) {
					expression.left = std::move(expression.left->left);
					rewrite(expression.arguments[0]);
					return;
				}
				if (expression.kind == ExpressionKind::Identifier && names.count(expression.name)) {
					throw refused(expression.name, expression.line);
				}
				if (expression.kind == ExpressionKind::Call) {
					for (ExpressionPtr& argument: expression.arguments) {
						if (argument->kind == ExpressionKind::Identifier && names.count(argument->name)) {
							const std::vector<FunctionDecl*> callees = calleesOf(unit, expression);
							const size_t index = static_cast<size_t>(&argument - expression.arguments.data());
							const bool takes = !callees.empty() && std::all_of(callees.begin(), callees.end(),
								[&](const FunctionDecl* callee) {
									const Type& type = callee->parameters[index].type;
									return type.isPointer && (type.addressSpace == AddressSpace::Device
										|| type.addressSpace == AddressSpace::Constant);
								});
							if (!takes) {
								throw refused(argument->name, expression.line);
							}
							continue;
						}
						rewrite(argument);
					}
					if (expression.left && expression.left->kind != ExpressionKind::Identifier) {
						rewrite(expression.left);
					}
					return;
				}
				for (ExpressionPtr* child: { &expression.left, &expression.right }) {
					if (*child) {
						rewrite(*child);
					}
				}
				for (ExpressionPtr& argument: expression.arguments) {
					rewrite(argument);
				}
				for (InitializerElement& element: expression.elements) {
					rewrite(element.value);
				}
			};
			forEachExpression(*function.body, rewrite);
		});
	}

	//
	// Thread pointer parameters given &x
	//

	using ParameterKey = std::pair<const FunctionDecl*, size_t>;

	bool isThreadPointer(const Parameter& parameter) {
		// A pointer to an array<T, N> (Tint's pointer to a private array) is one too: *p is the array.
		return parameter.type.isPointer && parameter.type.addressSpace == AddressSpace::Thread
			&& (!parameter.type.arrayLength || parameter.type.isStdArray) && parameter.type.resource == ResourceKind::None
			&& !parameter.type.isAtomic && !parameter.isReference && !parameter.name.empty();
	}

	// The uses of one thread pointer parameter: whether each is *p, p[0] or p->m, or p passed on to the
	// parameters listed.
	struct PointerUses {
		bool other = false;
		std::vector<ParameterKey> passedTo;
	};

	void lowerThreadPointers(TranslationUnit& unit) {
		// The candidates, by helper: a definition's parameter, and the call sites of each helper name.
		std::map<std::string, std::vector<FunctionDecl*>> byName;
		for (FunctionDecl& helper: unit.helpers) {
			byName[helper.name].push_back(&helper);
		}

		// Overloads are left to the emitter: which one a call picks is its business.
		std::set<ParameterKey> candidates;
		for (FunctionDecl& helper: unit.helpers) {
			if (!helper.body || byName[helper.name].size() != 1) {
				continue;
			}
			for (size_t i = 0; i < helper.parameters.size(); ++i) {
				if (isThreadPointer(helper.parameters[i])) {
					candidates.insert({ &helper, i });
				}
			}
		}
		if (candidates.empty()) {
			return;
		}

		// What each call passes to a candidate, and how each candidate is used in its own body.
		struct Argument {
			bool addressOf = false;
			std::optional<ParameterKey> forwarded;
		};
		std::map<ParameterKey, std::vector<Argument>> arguments;
		std::map<ParameterKey, PointerUses> uses;

		forEachFunction(unit, [&](FunctionDecl& function) {
			if (!function.body) {
				return;
			}
			std::map<std::string, ParameterKey> own;
			for (size_t i = 0; i < function.parameters.size(); ++i) {
				if (candidates.count({ &function, i })) {
					own.emplace(function.parameters[i].name, ParameterKey{ &function, i });
				}
			}
			std::function<void(Expression&)> scan = [&](Expression& expression) {
				const bool derefOrZero = expression.kind == ExpressionKind::Index && expression.arguments.size() == 1
					&& isLiteralZero(*expression.arguments[0]) && expression.left->kind == ExpressionKind::Identifier;
				const bool arrow = expression.kind == ExpressionKind::Member && expression.isArrow
					&& expression.left->kind == ExpressionKind::Identifier;
				if ((derefOrZero || arrow) && own.count(expression.left->name)) {
					if (derefOrZero) {
						scan(*expression.arguments[0]);
					}
					return;
				}
				if (expression.kind == ExpressionKind::Identifier) {
					const auto found = own.find(expression.name);
					if (found != own.end()) {
						uses[found->second].other = true;
					}
					return;
				}
				if (expression.kind == ExpressionKind::Call) {
					const auto callees = expression.left && expression.left->kind == ExpressionKind::Identifier
						? byName.find(expression.left->name) : byName.end();
					FunctionDecl* callee = callees != byName.end() && callees->second.size() == 1
						&& callees->second.front()->parameters.size() == expression.arguments.size()
						? callees->second.front() : nullptr;
					for (size_t i = 0; i < expression.arguments.size(); ++i) {
						Expression& argument = *expression.arguments[i];
						if (callee && candidates.count({ callee, i })) {
							Argument passed;
							if (isAddressOf(argument)) {
								passed.addressOf = true;
								scan(*argument.left);
							} else if (argument.kind == ExpressionKind::Identifier && own.count(argument.name)) {
								passed.forwarded = own.at(argument.name);
								uses[own.at(argument.name)].passedTo.push_back({ callee, i });
							} else {
								scan(argument);
							}
							arguments[{ callee, i }].push_back(passed);
							continue;
						}
						scan(argument);
					}
					if (expression.left && expression.left->kind != ExpressionKind::Identifier) {
						scan(*expression.left);
					}
					return;
				}
				for (Expression* child: { expression.left.get(), expression.right.get() }) {
					if (child) {
						scan(*child);
					}
				}
				for (ExpressionPtr& argument: expression.arguments) {
					scan(*argument);
				}
				for (InitializerElement& element: expression.elements) {
					scan(*element.value);
				}
			};
			forEachExpression(*function.body, [&](ExpressionPtr& slot) { scan(*slot); });
			// A local declared with the parameter's name hides it; the scan does not follow scopes, so such a
			// body keeps its pointer.
			std::function<void(Statement&)> declarations = [&](Statement& statement) {
				for (std::optional<VariableDeclaration>* declaration: { &statement.declaration, &statement.forInitializer }) {
					if (*declaration && own.count((*declaration)->name)) {
						uses[own.at((*declaration)->name)].other = true;
					}
				}
				for (StatementPtr& child: statement.children) {
					declarations(*child);
				}
				for (StatementPtr* branch: { &statement.thenBranch, &statement.elseBranch, &statement.forBody,
					&statement.whileBody }) {
					if (*branch) {
						declarations(**branch);
					}
				}
				for (StatementPtr& child: statement.switchPreamble) {
					declarations(*child);
				}
				for (SwitchCase& switchCase: statement.switchCases) {
					for (StatementPtr& child: switchCase.body) {
						declarations(*child);
					}
				}
			};
			declarations(*function.body);
		});

		// The largest set in which every candidate is used only as *p, p[0], p->m or passed on to another
		// in the set, and is given &x or another in the set at every call, of which it has one at least.
		bool changed = true;
		while (changed) {
			changed = false;
			for (auto candidate = candidates.begin(); candidate != candidates.end();) {
				const PointerUses& used = uses[*candidate];
				const auto& given = arguments[*candidate];
				bool keep = !used.other && !given.empty();
				for (const ParameterKey& to: used.passedTo) {
					keep = keep && candidates.count(to);
				}
				for (const Argument& argument: given) {
					keep = keep && (argument.addressOf || (argument.forwarded && candidates.count(*argument.forwarded)));
				}
				if (!keep) {
					candidate = candidates.erase(candidate);
					changed = true;
				} else {
					++candidate;
				}
			}
		}
		if (candidates.empty()) {
			return;
		}

		// The rewrite: the parameter is a reference, *p, p[0] and p->m name it, and &x at a call is x.
		forEachFunction(unit, [&](FunctionDecl& function) {
			std::set<std::string> own;
			for (size_t i = 0; i < function.parameters.size(); ++i) {
				if (candidates.count({ &function, i })) {
					own.insert(function.parameters[i].name);
				}
			}
			if (!function.body) {
				return;
			}
			std::function<void(ExpressionPtr&)> rewrite = [&](ExpressionPtr& slot) {
				Expression& expression = *slot;
				if (expression.kind == ExpressionKind::Index && expression.arguments.size() == 1
					&& isLiteralZero(*expression.arguments[0]) && expression.left->kind == ExpressionKind::Identifier
					&& own.count(expression.left->name)) {
					slot = std::move(expression.left);
					return;
				}
				if (expression.kind == ExpressionKind::Member && expression.isArrow
					&& expression.left->kind == ExpressionKind::Identifier && own.count(expression.left->name)) {
					expression.isArrow = false;
					return;
				}
				if (expression.kind == ExpressionKind::Call) {
					const auto callees = expression.left && expression.left->kind == ExpressionKind::Identifier
						? byName.find(expression.left->name) : byName.end();
					FunctionDecl* callee = callees != byName.end() && callees->second.size() == 1
						&& callees->second.front()->parameters.size() == expression.arguments.size()
						? callees->second.front() : nullptr;
					for (size_t i = 0; i < expression.arguments.size(); ++i) {
						ExpressionPtr& argument = expression.arguments[i];
						if (callee && candidates.count({ callee, i }) && isAddressOf(*argument)) {
							argument = std::move(argument->left);
						}
						rewrite(argument);
					}
					if (expression.left && expression.left->kind != ExpressionKind::Identifier) {
						rewrite(expression.left);
					}
					return;
				}
				for (ExpressionPtr* child: { &expression.left, &expression.right }) {
					if (*child) {
						rewrite(*child);
					}
				}
				for (ExpressionPtr& argument: expression.arguments) {
					rewrite(argument);
				}
				for (InitializerElement& element: expression.elements) {
					rewrite(element.value);
				}
			};
			forEachExpression(*function.body, rewrite);
		});
		for (const ParameterKey& key: candidates) {
			Parameter& parameter = const_cast<FunctionDecl*>(key.first)->parameters[key.second];
			parameter.type.isPointer = false;
			parameter.isReference = true;
		}
	}

}

void lowerPointerForms(TranslationUnit& unit, bool linkageObject) {
	lowerCarriers(unit);
	lowerArrayPointers(unit);
	if (!linkageObject) {
		lowerThreadPointers(unit);
	}
	// A thread pointer to array<T, N> that did not become a reference has no lowering: the emitter's thread
	// pointers point at a caller's elements, not at a whole array.
	for (const FunctionDecl& function: unit.helpers) {
		for (const Parameter& parameter: function.parameters) {
			if (parameter.type.isPointer && parameter.type.isStdArray && parameter.type.arrayLength
				&& parameter.type.addressSpace != AddressSpace::Device
				&& parameter.type.addressSpace != AddressSpace::Constant) {
				throw CompileError("parameter \"" + parameter.name + "\" of \"" + function.name + "\" is a pointer to "
					"array<T, N>, which mslc lowers only when every call gives it &a (or such a parameter of the caller) "
					"and the helper uses it only as *p, p[0] or passes it on");
			}
		}
	}
}

}
