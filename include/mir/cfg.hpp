#ifndef CBB_MIR_CFG_HPP
#define CBB_MIR_CFG_HPP

#include <variant>

#include <cstddef>

namespace cbb {

namespace mir {

struct blockid {
    std::size_t value;

    explicit constexpr blockid(std::size_t value): value(value) {}

    blockid &operator++();
 
    bool operator==(const blockid &) const = default;
};

struct localid {
    std::size_t value;

    explicit constexpr localid(std::size_t value): value(value) {}

    localid &operator++();

    bool operator==(const localid&) const = default;
};

struct mirid {
    std::size_t value;

    explicit constexpr mirid(std::size_t value): value(value) {}

    mirid &operator++();

    bool operator==(const mirid&) const = default;
};

struct load {
    mirid destination;
    localid source;

    constexpr load(mirid destination, localid source): destination(destination), source(source) {}
};

struct store {
    localid destination;
    mirid source;
};

struct operand {

};
    
} // namespace mir
    
} // namespace cbb


#endif // CBB_MIR_CFG_HPP