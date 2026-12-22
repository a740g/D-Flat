/* ------------- ini.c ------------- */
/*
 * Implementation TU for the vendored ini.h single-header library.
 * ini.h carries both the declarations (ini_t API) and, when
 * INI_IMPLEMENTATION is defined, the implementation. This file is the
 * one place that instantiates the implementation; every other consumer
 * just includes ini.h for the declarations.
 */

#define INI_IMPLEMENTATION
#include "ini.h"
