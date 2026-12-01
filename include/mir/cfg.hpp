#ifndef CBB_MIR_CFG_HPP
#define CBB_MIR_CFG_HPP

#include <variant>
#include <optional>
#include <vector>
#include <utility>

#include <cstddef>
#include <cstdint>

#include "analysis/ids.hpp"

namespace cbb {

namespace mir {

struct blockid {
    std::size_t value;

    explicit constexpr blockid(std::size_t value): value(value) {}

    constexpr blockid &operator++() {
        ++value;
        return *this;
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

struct operand {
    std::variant<literal, mirid> value;

    explicit constexpr operand(literal lit): value(lit) {}
    explicit constexpr operand(mirid id): value(id) {}
};

struct load {
    mirid destination;
    localid source;

    constexpr load(mirid destination, localid source): destination(destination), source(source) {}
};

struct store {
    localid destination;
    mirid source;

    constexpr store(localid destination, mirid source): destination(destination), source(source) {}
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

struct call {
    std::optional<mirid> destination;
    functionid callee;
    std::vector<operand> arguments;

    constexpr call(std::optional<mirid> destination, functionid callee, std::vector<operand> arguments):
        destination(destination), callee(callee), arguments(std::move(arguments)) {}
};

struct instruction {
    std::variant<load, store, binary, call> value;

    explicit constexpr instruction(load l): value(std::in_place_type<load>, std::move(l)) {}
    explicit constexpr instruction(store s): value(std::in_place_type<store>, std::move(s)) {}
    explicit constexpr instruction(binary b): value(std::in_place_type<binary>, std::move(b)) {}
    explicit constexpr instruction(call c): value(std::in_place_type<call>, std::move(c)) {}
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
};

struct function {
    functionid id;   

    std::vector<param> params;

    std::vector<basic_block> blocks;
};

} // namespace mir
    
} // namespace cbb


#endif // CBB_MIR_CFG_HPP