/*
 * Dictionary wrapper for the Diameter fuzzer.
 * Includes the freeDiameter dict_dcca extension source directly so that
 * the fuzzer does not need dlopen() or a running freeDiameter core.
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstrict-prototypes"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#include <freeDiameter/extension.h>

#define fd_ext_init fuzz_dict_dcca_ext_init
#define fd_ext_depends fuzz_dict_dcca_ext_depends
#include "../../subprojects/freeDiameter/extensions/dict_dcca/dict_dcca.c"
#undef fd_ext_init
#undef fd_ext_depends
#pragma GCC diagnostic pop

int fuzz_dict_dcca(void)
{
    return fuzz_dict_dcca_ext_init(
            FD_PROJECT_VERSION_MAJOR, FD_PROJECT_VERSION_MINOR, NULL);
}
