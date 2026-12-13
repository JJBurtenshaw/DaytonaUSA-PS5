#include "daytona_combined.hpp"
#include <stdexcept>
namespace combined {
[[noreturn,gnu::noinline]] void raise(int& order){ Guard inner{order,1}; throw std::runtime_error("daytona-eh"); }
}
