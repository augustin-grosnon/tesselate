#include "tesselate/Dialect/Tsl.hpp"

#include <tesselate/Dialect/TslDialect.cpp.inc>

#define GET_OP_CLASSES
#include <tesselate/Dialect/TslOps.cpp.inc>

namespace tesselate::tsl
{

void TslDialect::initialize()
{
    addOperations<
#define GET_OP_LIST
#include <tesselate/Dialect/TslOps.cpp.inc>
        >();
}

} // namespace tesselate::tsl
