#include "analysis/hir.hpp"

#include <utility>
#include <sstream>
#include <type_traits>
#include <cstddef>

namespace cbb {

namespace sema {

using core::type;

program::program(std::unique_ptr<core::arena> arena, std::vector<function*> body): arena(std::move(arena)), body(std::move(body)) {}

stmt::stmt(hirid id, exprstmt exprstmt): id(id), value(std::in_place_type<struct exprstmt>, std::move(exprstmt)) {}

stmt::stmt(hirid id, var_decl var_decl): id(id), value(std::in_place_type<struct var_decl>, std::move(var_decl)) {}

stmt::stmt(hirid id, block block): id(id), value(std::in_place_type<struct block>,std::move(block)) {}

stmt::stmt(hirid id, return_stmt return_stmt): id(id), value(std::in_place_type<struct return_stmt>, std::move(return_stmt)) {}

stmt::stmt(hirid id, if_stmt if_stmt): id(id), value(std::in_place_type<struct if_stmt>, std::move(if_stmt)) {}

stmt::stmt(hirid id, while_loop while_loop): id(id), value(std::in_place_type<struct while_loop>, std::move(while_loop)) {}

stmt::stmt(hirid id, break_stmt break_stmt): id(id), value(std::in_place_type<struct break_stmt>, std::move(break_stmt)) {}

stmt::stmt(hirid id, continue_stmt continue_stmt): id(id), value(std::in_place_type<struct continue_stmt>, std::move(continue_stmt)) {}

var_decl::var_decl(localid id, type_info type, expr *initaliser): id(id), type(type), initaliser(initaliser) {}

block::block(std::vector<stmt*> body): body(std::move(body)) {}

while_loop::while_loop(expr *condition, stmt *body): condition(condition), body(body) {}

exprstmt::exprstmt(struct expr *expr): expr(expr) {}

expr::expr(hirid id, type_info type, unary unary): id(id), type(type), value(std::in_place_type<struct unary>, std::move(unary)) {}

expr::expr(hirid id, type_info type, binary binary): id(id), type(type), value(std::in_place_type<struct binary>, std::move(binary)) {}

expr::expr(hirid id, type_info type, var_assign var_assign): id(id), type(type), value(std::in_place_type<struct var_assign>, std::move(var_assign)) {}

expr::expr(hirid id, type_info type, variable variable): id(id), type(type), value(std::in_place_type<struct variable>, std::move(variable)) {}

expr::expr(hirid id, type_info type, literal literal): id(id), type(type), value(std::in_place_type<struct literal>, std::move(literal)) {}

expr::expr(hirid id, type_info type, call call): id(id), type(type), value(std::in_place_type<struct call>, std::move(call)) {}

expr::expr(hirid id, type_info type, function_ref ref): id(id), type(type), value(std::in_place_type<function_ref>, std::move(ref)) {}

expr::expr(hirid id, type_info type, implicit_cast cast): id(id), type(type), value(std::in_place_type<implicit_cast>, std::move(cast)) {}

unary::unary(unarytype op, expr *operand): op(op), operand(operand) {}

return_stmt::return_stmt(std::optional<expr*> value): value(value) {}

if_stmt::if_stmt(expr *condition, stmt *body, stmt *else_clause): condition(condition), body(body), else_clause(else_clause) {}

binary::binary(binarytype op, expr *left, expr *right): op(op), left(left), right(right) {}

var_assign::var_assign(expr *target, expr *value): target(target), value(value) {}

variable::variable(localid id): id(id) {}

literal::literal(std::int32_t integer): value(integer) {}

literal::literal(bool value): value(value) {}

implicit_cast::implicit_cast(core::type target, expr *operand): target(target), operand(operand) {}

call::call(expr *callee, std::vector<expr*> arguments): callee(callee), arguments(std::move(arguments)) {}

function_block::function_block(hirid id, block body): id(id), body(body) {}

function_ref::function_ref(functionid id): id(id) {}

param::param(hirid id, localid local_id, enum type type): id(id), local_id(local_id), type(type) {}

function::function(functionid id, type return_type, std::optional<function_block> body, std::vector<param> params):
    id(id), return_type(return_type), body(body), params(std::move(params)) {}

void hir_formatter::format_expr(
    std::ostream& out,
    const expr* node,
    std::size_t depth
) {
    if (!node) {
        indent(out, depth);
        out << "<null>\n";
        return;
    }

    indent(out, depth);

    out << "expr " << node->id
        << " : " << type_name(node->type.type)
        << " (" << value_cat_name(node->type.category) << ")\n";

    std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;

        if constexpr (std::is_same_v<T, literal>) {
            indent(out, depth + 1);
            out << "literal ";

            std::visit([&](const auto& v) {
                using Literal = std::decay_t<decltype(v)>;
                if constexpr (std::is_same_v<Literal, bool>) {
                    out << (v ? "true" : "false");
                } else {
                    out << v;
                }
            }, value.value);

            out << '\n';
        }
        else if constexpr (std::is_same_v<T, variable>) {
            indent(out, depth + 1);
            out << "variable local " << value.id << '\n';
        }
        else if constexpr (std::is_same_v<T, function_ref>) {
            indent(out, depth + 1);
            out << "function_ref " << value.id << '\n';
        }
        else if constexpr (std::is_same_v<T, var_assign>) {
            indent(out, depth + 1);
            out << "var_assign\n";

            indent(out, depth + 2);
            out << "target:\n";
            format_expr(out, value.target, depth + 3);

            indent(out, depth + 2);
            out << "value:\n";
            format_expr(out, value.value, depth + 3);
        }
        else if constexpr (std::is_same_v<T, binary>) {
            indent(out, depth + 1);
            out << "binary " << binary_name(value.op) << '\n';

            indent(out, depth + 2);
            out << "left:\n";
            format_expr(out, value.left, depth + 3);

            indent(out, depth + 2);
            out << "right:\n";
            format_expr(out, value.right, depth + 3);
        }
        else if constexpr (std::is_same_v<T, unary>) {
            indent(out, depth + 1);
            out << "unary " << unary_name(value.op) << '\n';

            indent(out, depth + 2);
            out << "operand:\n";
            format_expr(out, value.operand, depth + 3);
        }
        else if constexpr (std::is_same_v<T, call>) {
            indent(out, depth + 1);
            out << "call\n";

            indent(out, depth + 2);
            out << "callee:\n";
            format_expr(out, value.callee, depth + 3);

            indent(out, depth + 2);
            out << "arguments:\n";

            for (const expr* argument : value.arguments) {
                format_expr(out, argument, depth + 3);
            }
        }
    }, node->value);
}

void hir_formatter::format_stmt(
    std::ostream& out,
    const stmt* node,
    std::size_t depth
) {
    if (!node) {
        indent(out, depth);
        out << "<null>\n";
        return;
    }

    indent(out, depth);
    out << "stmt " << node->id << '\n';

    std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;

        if constexpr (std::is_same_v<T, exprstmt>) {
            indent(out, depth + 1);
            out << "expr_stmt\n";

            format_expr(out, value.expr, depth + 2);
        }
        else if constexpr (std::is_same_v<T, var_decl>) {
            indent(out, depth + 1);
            out << "var_decl\n";

            indent(out, depth + 2);
            out << "local " << value.id
                << " : " << type_name(value.type.type)
                << " (" << value_cat_name(value.type.category) << ")\n";

            indent(out, depth + 2);
            out << "initializer:\n";

            format_expr(out, value.initaliser, depth + 3);
        }
        else if constexpr (std::is_same_v<T, block>) {
            indent(out, depth + 1);
            out << "block\n";

            for (const stmt* child : value.body) {
                format_stmt(out, child, depth + 2);
            }
        }
        else if constexpr (std::is_same_v<T, return_stmt>) {
            indent(out, depth + 1);
            out << "return\n";

            if (value.value.has_value()) {
                format_expr(out, *value.value, depth + 2);
            }
        } else if constexpr (std::is_same_v<T, if_stmt>) {
            indent(out, depth + 1);
            out << "if\n";

            indent(out, depth + 2);
            out << "condition:\n";
            format_expr(out, value.condition, depth + 3);

            indent(out, depth + 2);
            out << "body:\n";
            format_stmt(out, value.body, depth + 3);

            if (value.else_clause) {
                indent(out, depth + 2);
                out << "else:\n";
                format_stmt(out, value.else_clause, depth + 3);
            }
        } else if constexpr (std::is_same_v<T, while_loop>) {
            indent(out, depth + 1);
            out << "while\n";

            indent(out, depth + 2);
            out << "condition:\n";
            format_expr(out, value.condition, depth + 3);

            indent(out, depth + 2);
            out << "body:\n";
            format_stmt(out, value.body, depth + 3);
        } else if constexpr (std::is_same_v<T, break_stmt>) {
            indent(out, depth + 1);
            out << "break\n";
        } else if constexpr (std::is_same_v<T, continue_stmt>) {
            indent(out, depth + 1);
            out << "continue\n";
        }
    }, node->value);
}

std::string hir_formatter::format(const program& program) {
    std::ostringstream out;

    out << "program\n";

    for (const function* function : program.body) {
        if (!function) {
            indent(out, 1);
            out << "<null>\n";
            continue;
        }

        indent(out, 1);
        out << "function " << function->id
            << " -> " << type_name(function->return_type) << '\n';

        indent(out, 2);
        out << "parameters:\n";

        for (const param& param : function->params) {
            indent(out, 3);
            out << "param " << param.id
                << " local " << param.local_id
                << " : " << type_name(param.type) << '\n';
        }

        indent(out, 2);
        out << "body:\n";

        if (function->body.has_value()) {
            indent(out, 3);
            out << "function_block " << function->body->id << '\n';

            for (const stmt* child : function->body->body.body) {
                format_stmt(out, child, 4);
            }
        }
        else {
            indent(out, 3);
            out << "<no body>\n";
        }
    }

    return out.str();
}

void hir_formatter::indent(std::ostream& out, std::size_t depth) {
    for (std::size_t i = 0; i < depth; ++i) {
        out << "    ";
    }
}

const char* hir_formatter::type_name(type t) {
    switch (t) {
        case type::bool_:
            return "bool";
        case type::int_:
            return "int";
        case type::error:
            return "<error>";
        default:
            return "unknown";
    }
}

const char* hir_formatter::value_cat_name(value_cat cat) {
    switch (cat) {
        case value_cat::invalid:
            return "<invalid>";
        case value_cat::lvalue:
            return "lvalue";
        case value_cat::rvalue:
            return "rvalue";
        default:
            return "unknown";
    }
}

const char* hir_formatter::binary_name(binarytype op) {
    switch (op) {
        case binarytype::add:         return "+";
        case binarytype::sub:         return "-";
        case binarytype::mul:         return "*";
        case binarytype::div:         return "/";
        case binarytype::logical_and: return "&&";
        case binarytype::logical_or:  return "||";
        case binarytype::equal:       return "==";
        case binarytype::not_equal:   return "!=";
        case binarytype::greater:     return ">";
        case binarytype::greater_eq:  return ">=";
        case binarytype::less:        return "<";
        case binarytype::less_eq:     return "<=";
    }

    return "unknown";
}

const char* hir_formatter::unary_name(unarytype op) {
    switch (op) {
        case unarytype::negate:      return "-";
        case unarytype::logical_not: return "!";
    }

    return "unknown";
}
    
} // namespace sema

    
} // namespace cbb
