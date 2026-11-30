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

}

void lowerPointerForms(TranslationUnit& unit, bool linkageObject) {
	(void)linkageObject;
	lowerArrayPointers(unit);
}

}
