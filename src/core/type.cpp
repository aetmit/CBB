#include "core/type.hpp"

namespace cbb {

namespace core {


std::ostream &operator<<(std::ostream &os, const type &type) {
    switch (type) {
        case type::bool_:
            os << "bool";
            break;
        case type::int_:
            os << "int";
            break;
        case type::error:
            os << "error";
            break;
    }
    
    return os;
}
    

} // namespace core

} // namespace cbb