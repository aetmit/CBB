#include "mir/cfg.hpp"

namespace cbb {

namespace mir {

blockid &blockid::operator++() {
    ++value;
    return *this;
}

localid &localid::operator++() {
    ++value;
    return *this;
}

mirid &mirid::operator++() {
    ++value;
    return *this;
}
    
} // namespace core
    
} // namespace cbb
