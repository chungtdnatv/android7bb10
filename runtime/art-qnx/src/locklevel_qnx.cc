#include "base/mutex.h"

#include <ostream>

namespace art {
std::ostream& operator<<(std::ostream& os, const LockLevel& level) {
  return os << static_cast<int>(level);
}
}  // namespace art
