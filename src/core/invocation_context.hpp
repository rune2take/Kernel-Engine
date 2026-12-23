#pragma once
#include <cstddef>
namespace knl::detail {
inline thread_local std::size_t invocation_depth=0;
}
