#ifndef CBB_ANALYSIS_TYPES_HPP
#define CBB_ANALYSIS_TYPES_HPP

#include <sstream>
#include <optional>

#include <cstdint>

#include "core/diagnostics.hpp"
#include "core/span.hpp"
#include "parser/ast.hpp"
#include "analysis/context.hpp"
#include "analysis/type.hpp"

namespace cbb {

namespace sema {

class type_checker {
public:
    type_checker();

    void check(const parser::program &program, context &ctx);

private:

    template <class T>
    void error(T message, core::span span, context ctx) {
        std::stringstream ss;
        ss << message;
        ctx.diagnostics.push_back(core::diagnostic::error(ss.str(), span));
    }

    struct nodedata {
        parser::nodeid id;
        core::span span;
        
        constexpr nodedata(parser::nodeid id, core::span span): id(id), span(span) {}
    };

    core::type get_annotation_type(parser::type_syntax syntax) const;

    enum class conversion_type {
        // types are the same
        identity,

        // bool to int
        booltint,
        // int to bool
        inttbool,

        // unable to convertable?
        // grammar idk
        invalid,
    };

    conversion_type convertible(core::type from, core::type target) const;
    // centralised logic for making a decision on what convertible returned
    bool inter_convertible(conversion_type type, parser::nodeid id, context &ctx);

    std::optional<core::type> check_binary_type(parser::binaryop_type op, core::type lhs, core::type rhs) const;
    std::optional<core::type> check_unary_type(parser::unaryop_type op, core::type a) const;

    // internal representation of all the things that we need to keep track of when type checking
    // a function
    struct function_context {
        core::type return_type; 
        functionid id;

        constexpr function_context(core::type return_type, functionid id): return_type(return_type), id(id) {}
    };

    std::optional<function_context> function_context_;

    void check_function(const parser::function &function, context &ctx);

    void check_stmt(const parser::stmt &stmt, context &ctx);
    void check_block(const parser::block &block, nodedata data, context &ctx);
    void check_exprstmt(const parser::exprstmt &exprstmt, nodedata data, context &ctx);
    void check_vardecl(const parser::var_decl &var_decl, nodedata data, context &ctx);
    void check_return_stmt(const parser::return_stmt &return_stmt, nodedata data, context &ctx);
    void check_if_stmt(const parser::if_stmt &if_stmt, nodedata data, context &ctx);
    void check_while_loop(const parser::while_loop &while_loop, nodedata data, context &ctx);
    void check_continue(const parser::continue_stmt &continue_stmt, nodedata data, context &ctx);
    void check_break(const parser::break_stmt &break_stmt, nodedata data, context &ctx);

    type_info check_expr(const parser::expr &expr, context &ctx);
    type_info check_binary(const parser::binary &binary, nodedata data, context &ctx);
    type_info check_literal(const parser::literal &literal, nodedata data, context &ctx);
    type_info check_int_literal(std::uint64_t integer, nodedata data, context &ctx);
    type_info check_boolean_literal(bool boolean, nodedata data, context &ctx);
    type_info check_unary(const parser::unary &unary, nodedata data, context &ctx);
    type_info check_variable(const parser::variable &variable, nodedata data, context &ctx);
    type_info check_var_assign(const parser::var_assign &var_assign, nodedata data, context &ctx);
    type_info check_call(const parser::call &call, nodedata data, context &ctx);
};
    
} // namespace sema

    
} // namespace cbb


#endif // CBB_ANALYSIS_TYPES_HPP