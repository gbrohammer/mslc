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
		return parameter.type.isPointer && parameter.type.addressSpace == AddressSpace::Thread
			&& !parameter.type.arrayLength && parameter.type.resource == ResourceKind::None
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
	lowerArrayPointers(unit);
	if (!linkageObject) {
		lowerThreadPointers(unit);
	}
}

}
