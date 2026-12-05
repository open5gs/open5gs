/*
 * Dictionary wrapper for the Diameter fuzzer.
 * Includes the freeDiameter dict_mip6a extension source directly so that
 * the fuzzer does not need dlopen() or a running freeDiameter core.
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstrict-prototypes"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#include <freeDiameter/extension.h>

#define fd_ext_init fuzz_dict_mip6a_ext_init
#define fd_ext_depends fuzz_dict_mip6a_ext_depends
#include "../../subprojects/freeDiameter/extensions/dict_mip6a/dict_mip6a.c"
#undef fd_ext_init
#undef fd_ext_depends
#pragma GCC diagnostic pop

int fuzz_dict_mip6a(void)
{
    return fuzz_dict_mip6a_ext_init(
            FD_PROJECT_VERSION_MAJOR, FD_PROJECT_VERSION_MINOR, NULL);
}
