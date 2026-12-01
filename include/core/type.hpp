#ifndef CBB_CORE_TYPE_HPP
#define CBB_CORE_TYPE_HPP

#include <ostream>

namespace cbb {

namespace core {

enum class type {
    int_,

    bool_,

    error,
};

std::ostream &operator<<(std::ostream &os, const type &type);

} // namespace core

} // namespace cbb

#endif // CBB_CORE_TYPE_HPP