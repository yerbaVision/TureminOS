// Firmware version. Local builds are "dev"; the release build (tools/build_release.sh) passes
// -DFW_MAJOR=1 -DFW_MINOR=2 -DFW_PATCH=3 (numbers only, no quoting trouble in build flags).
#pragma once
#ifdef FW_MAJOR
#define FW_STR2(x) #x
#define FW_STR(x) FW_STR2(x)
#define FW_VERSION "v" FW_STR(FW_MAJOR) "." FW_STR(FW_MINOR) "." FW_STR(FW_PATCH)
#else
#define FW_VERSION "dev"
#endif
