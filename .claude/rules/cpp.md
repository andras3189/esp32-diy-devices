---
paths:
  - "platformio/**/*.cpp"
  - "platformio/**/*.h"
---

# C++ coding
- Avoid `String` objects because they can cause heap fragmentation.
- Avoid dynamic heap allocations because of possible memory fragmentation during long uptimes.
- Respect the formatting in `.clang-format`.
- Keep lines shorter than 135 characters if possible.
- Each module root in `lib/<module-name>` is on the include path; include headers relative to their module root
  (e.g., `#include "dataStream/DataStream.h"` from `hal`, `#include "dataStream/HttpDataStream.h"` from `esp32-hal`)
  rather than using `../` relative paths across modules.
