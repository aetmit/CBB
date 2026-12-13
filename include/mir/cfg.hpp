#ifndef CBB_MIR_CFG_HPP
#define CBB_MIR_CFG_HPP

#include <variant>
#include <optional>
#include <vector>
#include <utility>
#include <string>

#include <cstddef>
#include <cstdint>

#include "analysis/ids.hpp"
#include "core/type.hpp"

namespace cbb {

namespace mir {

struct blockid {
    std::size_t value;

    explicit constexpr blockid(std::size_t value): value(value) {}

    constexpr blockid &operator++() {
        ++value;
        return *this;
    }

    constexpr blockid operator++(int) {
        blockid tmp = *this;
        ++(*this);
        return tmp;
    }
 
    constexpr bool operator==(const blockid &) const = default;
};

struct localid {
    std::size_t value;

    explicit constexpr localid(std::size_t value): value(value) {}

    constexpr localid &operator++() {
        ++value;
        return *this;
    }

    constexpr bool operator==(const localid&) const = default;
};

struct mirid {
    std::size_t value;

    explicit constexpr mirid(std::size_t value): value(value) {}

    constexpr mirid &operator++() {
        ++value;
        return *this;
    }

    constexpr mirid operator++(int) {
        mirid tmp = *this;
        ++(*this);
        return tmp;
    }

    constexpr bool operator==(const mirid&) const = default;
};

struct functionid {
    std::size_t value;
    
    explicit constexpr functionid(std::size_t value): value(value) {}

    constexpr functionid &operator++() {
        ++value;
        return *this;
    }

    constexpr bool operator==(const functionid&) const = default;

    explicit constexpr functionid(const sema::functionid &other): value(other.value) {}
};

struct literal {
    std::variant<std::int32_t, bool> value;

    explicit constexpr literal(std::int32_t value): value(value) {}
    explicit constexpr literal(bool value): value(value) {}
};

struct function_ref {
    functionid function;

    explicit constexpr function_ref(functionid function): function(function) {}
};

struct operand {
    std::variant<literal, mirid, function_ref> value;

    explicit constexpr operand(literal lit): value(lit) {}
    explicit constexpr operand(mirid id): value(id) {}
    explicit constexpr operand(function_ref ref): value(ref) {}
};

struct load {
    mirid destination;
    localid source;

    constexpr load(mirid destination, localid source): destination(destination), source(source) {}
};

struct store {
    // where we are storing
    localid destination;
    // thing we are storing
    operand source;
    // result of the actual store instruction
    operand out;

    constexpr store(localid destination, operand source, operand out):
        destination(destination), source(source), out(out) {}
};

enum class binarytype {
    add,
    sub,
    mul,
    div,

    equal,
    not_equal,
    less,
    less_equal,
    greater,
    greater_equal,

    logical_and,
    logical_or,
};

struct binary {
    mirid destination;
    binarytype op;
    operand left;
    operand right;

    constexpr binary(mirid destination, binarytype op, operand left, operand right): 
        destination(destination), op(op), left(left), right(right) {}
};

enum class unarytype {
    negate,
    logical_not,
};

struct unary {
    mirid destination;
    unarytype op;
    operand value;

    constexpr unary(mirid destination, unarytype op, operand value): destination(destination), op(op), value(value) {}
};

struct call {
    std::optional<mirid> destination;
    operand callee;
    std::vector<operand> arguments;

    constexpr call(std::optional<mirid> destination, operand callee, std::vector<operand> arguments):
        destination(destination), callee(callee), arguments(std::move(arguments)) {}
};

struct instruction {
    std::variant<load, store, binary, call, unary> value;

    explicit constexpr instruction(load l): value(std::in_place_type<load>, std::move(l)) {}
    explicit constexpr instruction(store s): value(std::in_place_type<store>, std::move(s)) {}
    explicit constexpr instruction(binary b): value(std::in_place_type<binary>, std::move(b)) {}
    explicit constexpr instruction(call c): value(std::in_place_type<call>, std::move(c)) {}
    explicit constexpr instruction(unary u): value(std::in_place_type<unary>, std::move(u)) {}
};

// we dont do return_stmt like we did in hir and ast because statements dont exist in the same way
struct return_ {
    std::optional<operand> value;

    constexpr return_(std::optional<operand> value): value(value) {}
};

struct jmp {
    blockid target;

    constexpr jmp(blockid target): target(target) {}
};

struct jmp_if {
    operand condition;
    blockid true_block;
    blockid false_block;

    constexpr jmp_if(operand condition, blockid true_block, blockid false_block): condition(condition), true_block(true_block), false_block(false_block) {}
};

struct unreachable {
    constexpr unreachable() = default;
};

struct terminator {
    std::variant<return_, jmp, jmp_if, unreachable> value;

    explicit constexpr terminator(return_ r): value(std::in_place_type<return_>, std::move(r)) {}
    explicit constexpr terminator(jmp jump): value(std::in_place_type<jmp>, std::move(jump)) {}
    explicit constexpr terminator(jmp_if jump): value(std::in_place_type<jmp_if>, std::move(jump)) {}
    explicit constexpr terminator(unreachable u): value(std::in_place_type<unreachable>, std::move(u)) {}
};

struct basic_block {
    blockid id;

    std::vector<instruction> instructions;

    // optional so that it can be empty while being constructed
    std::optional<terminator> term;

    constexpr basic_block(blockid id, std::vector<instruction> instructions, std::optional<terminator> term): 
        id(id), instructions(std::move(instructions)), term(std::move(term)) {}
};

struct param {
    localid local;
    core::type type;

    constexpr param(localid local, core::type type): local(local), type(type) {}
};

struct function {
    functionid id;   

    core::type return_type;

    std::vector<param> params;

    // indexed via localids
    std::vector<core::type> locals;

    // if a function has a bosy then its entry will always be the first element
    std::vector<basic_block> blocks;

    constexpr function(functionid id, core::type return_type, std::vector<param> params, std::vector<core::type> locals, std::vector<basic_block> blocks):
        id(id), return_type(return_type), params(std::move(params)), locals(std::move(locals)), blocks(std::move(blocks)) {}
};

struct mod {
    std::vector<function> functions;

    constexpr mod(std::vector<function> functions): functions(std::move(functions)) {}
};

class cfg_formatter {
public:
    cfg_formatter() = default;

    std::string format(const mod &program);
private:
};

} // namespace mir
    
} // namespace cbb


#endif // CBB_MIR_CFG_HPP