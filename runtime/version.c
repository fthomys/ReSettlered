/* What the main menu shows about this build (patches/<version>/name.c) */
#include "rt.h"
#include "version.h"

const char rt_revision[] = RESETTLERED_REV;

#if defined(_WIN32)
const char rt_platform[] = "Windows";
#elif defined(__APPLE__)
const char rt_platform[] = "macOS";
#elif defined(__linux__)
const char rt_platform[] = "Linux";
#else
const char rt_platform[] = "Unix";
#endif
