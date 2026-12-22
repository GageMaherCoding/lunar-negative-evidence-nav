#pragma once
#include "lunar/registration.hpp"
#include <istream>
namespace lunar {
// Read exactly the documented binary 16-bit PGM subset exported by the data adapter.
[[nodiscard]] Image read_pgm(std::istream& input);
}
