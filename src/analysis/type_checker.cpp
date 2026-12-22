#include "analysis/type_checker.hpp"

#include <limits>
#include <ranges>
#include <sstream>

#include <cassert>

#include "core/overloaded.hpp"
#include "core/error.hpp"

namespace cbb {

namespace sema {

namespace ast = parser;
using core::type;

type_checker::type_checker(): function_context_(std::nullopt) {}

void type_checker::check(const ast::program &program, context &ctx) {
    for (auto it = program.body.begin(); it != program.body.end(); ++it) {
        check_function(**it, ctx);
    }
}

void type_checker::check_function(const ast::function &function, context &ctx) {
    function_context_ = function_context(
        get_annotation_type(function.return_type),
        ctx.functions.at(function.id)
    );

    std::ranges::for_each(function.params, [&](const auto &param) {
        localid id = ctx.variables.at(param.id);
        type param_type = get_annotation_type(param.type);

        ctx.var_types.emplace(id, type_info(param_type, value_cat::lvalue));
    });

    if (function.body) {
        for (const auto *stmt : function.body->body.body) {
            check_stmt(*stmt, ctx);
        }
    }

    function_context_.reset();
}

void type_checker::check_stmt(const ast::stmt &stmt, context &ctx) {
    nodedata data(stmt.id, stmt.span);

    std::visit(core::overloaded {
        [&](const ast::block &block) {
            check_block(block, data, ctx);
        },
        [&](const ast::exprstmt &exprstmt) {
            check_exprstmt(exprstmt, data, ctx);
        },
        [&](const ast::var_decl &decl) {
            check_vardecl(decl, data, ctx);
        },
        [&](const ast::return_stmt &return_stmt) {
            check_return_stmt(return_stmt, data, ctx);
        },
        [&](const ast::if_stmt &if_stmt) {
            check_if_stmt(if_stmt, data, ctx);
        },
        [&](const ast::while_loop &while_loop) {
            check_while_loop(while_loop, data, ctx);
        },
        [&](const ast::break_stmt &break_stmt) {
            check_break(break_stmt, data, ctx);
        },
        [&](const ast::continue_stmt &continue_stmt) {
            check_continue(continue_stmt, data, ctx);
        },
        [](std::monostate) {
            UNREACHABLE();
        }
    }, stmt.value);
}

void type_checker::check_while_loop(const parser::while_loop &while_loop, nodedata, context &ctx) {
    type cond_type = check_expr(*while_loop.condition, ctx).type;

    if (cond_type != type::error && cond_type != type::bool_) {
        error("while loop condition must have type 'bool'", while_loop.condition->span, ctx);
        return;
    }

    check_stmt(*while_loop.body, ctx);
}

void type_checker::check_continue(const parser::continue_stmt&, nodedata, context&) {
    // do nothing
}

void type_checker::check_break(const parser::break_stmt &, nodedata, context&) {
    // no nothign
}

void type_checker::check_if_stmt(const ast::if_stmt &if_stmt, nodedata, context &ctx) {
    type cond_type = check_expr(*if_stmt.condition, ctx).type;

    if (cond_type != type::error && cond_type != type::bool_) {
        error("if statement condition must have type 'bool'", if_stmt.condition->span, ctx);
        return;
    }

    check_stmt(*if_stmt.body, ctx);

    if (if_stmt.else_clause) {
        check_stmt(*if_stmt.else_clause, ctx);
    }
}

void type_checker::check_return_stmt(const ast::return_stmt &return_stmt, nodedata data, context &ctx) {
    if (return_stmt.value) {
        type_info return_type = check_expr(*return_stmt.value, ctx);
        
        assert(function_context_.has_value());

        function_context fn_ctx = function_context_.value();

        if (!inter_convertible(convertible(return_type.type, fn_ctx.return_type), return_stmt.value->id, ctx)) {
            std::ostringstream oss;
            oss << "returning '";
            oss << return_type.type;
            oss << "' from a function with incompatible result type '";
            oss << fn_ctx.return_type;
            oss << "'";
            error(oss.str(), data.span, ctx);
            return;
        }
    }
}

void type_checker::check_vardecl(const ast::var_decl &decl, nodedata data, context &ctx) {
    localid id = ctx.variables.at(data.id);

    type type_annotation = get_annotation_type(decl.type_annotation);

    if (decl.initialiser == nullptr) {
        ctx.var_types.emplace(id, type_info(type_annotation, value_cat::lvalue));
    } else {
        type_info init_type = check_expr(*decl.initialiser, ctx);

        // check if the type of the expression can be assigned to 
        if (!inter_convertible(convertible(init_type.type, type_annotation), decl.initialiser->id, ctx)) {
            error("type mismatch", data.span, ctx);
            return;
        }

        ctx.var_types.emplace(id, type_info(type_annotation, value_cat::lvalue));
    }
}

bool type_checker::inter_convertible(conversion_type type, ast::nodeid id, context &ctx) {
    switch (type) {
        case conversion_type::identity:
            return true;
        case conversion_type::invalid:
            return false;
        case conversion_type::booltint:
            ctx.conversions.emplace(id, core::type::int_);
            return true;
        case conversion_type::inttbool:
            ctx.conversions.emplace(id, core::type::bool_);
            return true;
    }
}

type_checker::conversion_type type_checker::convertible(type from, type target) const {
    if (from == target) {
        return conversion_type::identity;
    }

    static_assert(static_cast<int>(type::error) == 2, "fix type checking");

    if (from == type::error || target == type::error) {
        return conversion_type::identity;
    }

    switch (from) {
        case type::int_: 
            switch (target) {
                case type::bool_:
                    return conversion_type::inttbool;
                case type::int_:
                    return conversion_type::identity;
                case type::error:
                    UNREACHABLE();
                    break;
            }
            break;
        case type::bool_:
            switch (target) {
                case type::int_:
                    return conversion_type::booltint;
                case type::bool_:
                    return conversion_type::identity;
                case type::error:
                    UNREACHABLE();
                    break;
            }
            break;
        case type::error:
            // do nothing because it should be unreachable
            UNREACHABLE();
            break;
    }

    return conversion_type::invalid;
}

void type_checker::check_block(const ast::block &block, nodedata, context &ctx) {
    for (auto it = block.body.begin(); it != block.body.end(); ++it) {
        check_stmt(**it, ctx);
    }
}

void type_checker::check_exprstmt(const ast::exprstmt &exprstmt, nodedata, context &ctx) {
    check_expr(*exprstmt.expr, ctx);
}

type_info type_checker::check_expr(const ast::expr &expr, context &ctx) {
    type_info res = std::visit(core::overloaded {
        [&](const ast::binary &binary) -> type_info {
            return check_binary(binary, nodedata(expr.id, expr.span), ctx);
        },
        [&](const ast::literal &literal) -> type_info {
            return check_literal(literal, nodedata(expr.id, expr.span), ctx);
        },
        [&](const ast::unary &unary) -> type_info {
            return check_unary(unary, nodedata(expr.id, expr.span), ctx);
        },
        [&](const ast::variable &variable) -> type_info {
            return check_variable(variable, nodedata(expr.id, expr.span), ctx);
        },
        [&](const ast::var_assign &var_assign) -> type_info {
            return check_var_assign(var_assign, nodedata(expr.id, expr.span), ctx);
        },
        [&](const ast::call &call) -> type_info {
            return check_call(call, nodedata(expr.id, expr.span), ctx);
        },
        [](std::monostate) -> type_info {
            UNREACHABLE();
        }
    }, expr.value);

    ctx.types.emplace(expr.id, res);

    return res;
}

type_info type_checker::check_call(const ast::call &call, nodedata data, context &ctx) {
    if (auto it = ctx.function_refs.find(call.callee->id); it != ctx.function_refs.end()) {
        function_info info = ctx.func_info.at(it->second);

        if (info.sig.param_types.size() > call.arguments.size()) {
            error("too few arguments to a function call", data.span, ctx);
            return type_info::error;
        } else if (info.sig.param_types.size() < call.arguments.size()) {
            error("too many arguments to a function call", data.span, ctx);
            return type_info::error;
        }

        for (std::size_t i = 0; i < call.arguments.size(); ++i) {
            type_info arg_type = check_expr(*call.arguments[i], ctx);

            type param_type = info.sig.param_types[i];

            if (!inter_convertible(convertible(arg_type.type, param_type), call.arguments[i]->id, ctx)) {
                error("argument type mismatch", call.arguments[i]->span, ctx);
            }
        }

        return type_info(info.sig.return_type, value_cat::rvalue);

    } else {
        error("attempt to use operator '()' on uncallable object", data.span, ctx);
        return type_info::error;
    }
}

type_info type_checker::check_var_assign(const ast::var_assign &var_assign, nodedata data, context &ctx) {
    type_info value_type = check_expr(*var_assign.value, ctx);
    type_info target_type = check_expr(*var_assign.target, ctx);

    if (!inter_convertible(convertible(value_type.type, target_type.type), var_assign.value->id, ctx)) {
        error("type mismatch", data.span, ctx);
        return type_info::error;
    }

    if (target_type.category == value_cat::rvalue) {
        error("target for assignment expression must be lvalue", data.span, ctx);
        return type_info::error;
    }

    return type_info(target_type.type, value_cat::rvalue);
}

type_info type_checker::check_variable(const ast::variable&, nodedata data, context &ctx) {
    // we use at here because these variables should exist and this is guarenteed by name resolution
    localid id = ctx.variables.at(data.id);
    return ctx.var_types.at(id);
}

type_info type_checker::check_unary(const ast::unary &unary, nodedata data, context &ctx) {
    type_info operand_type = check_expr(*unary.operand, ctx);

    std::optional<type> res = check_unary_type(unary.op.node, operand_type.type);

    if (!res) {
        std::ostringstream oss;
        oss << "unary operator '";
        oss << unary.op.node;
        oss << "' cannot be applied to type: '";
        oss << operand_type.type;
        oss << "'";
        error(oss.str(), data.span, ctx);
        return type_info(type::error, value_cat::invalid); 
    }

    return type_info(*res, value_cat::rvalue);
}

type_info type_checker::check_binary(const ast::binary &binary, nodedata data, context &ctx) {
    type_info left_type = check_expr(*binary.left, ctx);
    type_info right_type = check_expr(*binary.right, ctx);

    std::optional<type> res = check_binary_type(binary.op.node, left_type.type, right_type.type);

    if (!res) {
        std::ostringstream oss;
        oss << "binary operator '";
        oss << binary.op.node;
        oss << "' cannot be applied to types: '";
        oss << left_type.type;
        oss << "' and '";
        oss << right_type.type;
        oss << "'";
        error(oss.str(), data.span, ctx);
        return type_info(type::error, value_cat::invalid);
    }

    return type_info(*res, value_cat::rvalue);
}

type_info type_checker::check_literal(const ast::literal &literal, nodedata data, context &ctx) {
    type_info res = std::visit(core::overloaded {
        [&, this](std::uint64_t integer) -> type_info {
            return check_int_literal(integer, data, ctx);
        },
        [&, this](bool boolean) -> type_info {
            return check_boolean_literal(boolean, data, ctx);
        }
    }, literal.value);

    return res;
}

type_info type_checker::check_boolean_literal(bool, nodedata, context&) {
    return type_info(type::bool_, value_cat::rvalue);
}

type_info type_checker::check_int_literal(std::uint64_t integer, nodedata, context&) {
    if (integer <= std::numeric_limits<std::uint32_t>::max()) {
        return type_info(type::int_, value_cat::rvalue); 
    } else {
        // larger integer types not yet implemented
        UNIMPLEMENTED();
    }
}

std::optional<type> type_checker::check_unary_type(ast::unaryop_type op, type a) const {
    if (a == type::error) {
        return type::error;
    }

    static_assert(static_cast<int>(type::error) == 2, "fix type checking");
    using ast::unaryop_type;

    switch (op) {
        case unaryop_type::logical_not:
            if (a != type::bool_) {
                return std::nullopt;
            }
            return type::bool_;
        case unaryop_type::negate:
            if (a != type::int_) {
                return std::nullopt;
            }
            return type::int_;
    }
}

std::optional<type> type_checker::check_binary_type(ast::binaryop_type op, type lhs, type rhs) const {
    if (lhs == type::error || rhs == type::error) {
        return type::error;
    }

    // i cannot be bothered to type that too many times in the switches
    using ast::binaryop_type;

    static_assert(static_cast<int>(type::error) == 2, "fix type checking");

    switch (op) {
        case binaryop_type::add:
        case binaryop_type::sub:
        case binaryop_type::mul:
        case binaryop_type::div:
            if (lhs == type::int_ && rhs == type::int_) {
                return type::int_;
            } else {
                return std::nullopt;
            }
            break;
        case binaryop_type::equal:
        case binaryop_type::not_equal:
            if (lhs == type::int_ && rhs == type::int_) {
                return type::bool_;
            } else if (lhs == type::bool_ && rhs == type::bool_) {
                return type::bool_;
            }
            return std::nullopt;
        case binaryop_type::logical_and:
        case binaryop_type::logical_or:
            if (lhs == type::bool_ && rhs == type::bool_) {
                return type::bool_;
            } else {
                return std::nullopt;
            }
        case binaryop_type::greater:
        case binaryop_type::greater_eq:
        case binaryop_type::less:
        case binaryop_type::less_eq:
            if (lhs == type::int_ && rhs == type::int_) {
                return type::bool_;
            } else {
                return std::nullopt;
            }
    }

    return type::int_;
}

type type_checker::get_annotation_type(parser::type_syntax syntax) const {
    using ast::type_syntax_type;

    switch (syntax.type) {
        case type_syntax_type::int_:        
            return type::int_;
        case type_syntax_type::bool_:
            return type::bool_;
        default:
            return type::error;
    }
}
    
} // namespace sema

    
} // namespace cbb
