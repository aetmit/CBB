#ifndef CBB_MIR_BUILDER_HPP
#define CBB_MIR_BUILDER_HPP


#include "analysis/hir.hpp"
#include "mir/cfg.hpp"

namespace cbb {

namespace mir {

class builder {
public:
    builder();

    mod compile_program(const sema::program &program);

private:

};

} // namespace mir

} // namespace cbb

#endif // CBB_MIR_BUILDER_HPP