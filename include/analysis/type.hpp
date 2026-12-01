#ifndef CBB_ANALYSIS_TYPE_HPP
#define CBB_ANALYSIS_TYPE_HPP

#include "core/type.hpp"

namespace cbb {

namespace sema {


enum class value_cat {
    lvalue,
    rvalue,

    invalid,
};

struct type_info {
    core::type type; 
    value_cat category;

    constexpr type_info(enum core::type type, value_cat category): type(type), category(category) {}

    static const type_info error;

    bool operator==(const type_info &other) const;
    bool operator!=(const type_info &other) const;
};

inline constexpr type_info type_info::error(core::type::error, value_cat::invalid);
    
} // namespace sema

    
} // namespace cbb


#endif // CBB_ANALYSIS_TYPE_HPP