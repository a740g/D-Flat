/* ---------------- version.h ---------------- */
/* Library version: strict SemVer (MAJOR.MINOR.PATCH), nothing else. */
#ifndef VERSION_H
#define VERSION_H

/* ---- version (SemVer) ---- */
#define DFLAT_VERSION_MAJOR 3
#define DFLAT_VERSION_MINOR 3
#define DFLAT_VERSION_PATCH 0

#define DFLAT_VERSION_STR_HELPER(x) #x
#define DFLAT_VERSION_STR(x) DFLAT_VERSION_STR_HELPER(x)
#define DFLAT_VERSION DFLAT_VERSION_STR(DFLAT_VERSION_MAJOR) "." DFLAT_VERSION_STR(DFLAT_VERSION_MINOR) "." DFLAT_VERSION_STR(DFLAT_VERSION_PATCH)

#endif /* VERSION_H */
