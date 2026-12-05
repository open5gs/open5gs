/*
 * Dictionary wrapper for the Diameter fuzzer.
 * Includes the freeDiameter dict_dcca_3gpp extension source directly so that
 * the fuzzer does not need dlopen() or a running freeDiameter core.
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstrict-prototypes"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#include <freeDiameter/extension.h>

#define fd_ext_init fuzz_dict_dcca_3gpp_ext_init
#define fd_ext_depends fuzz_dict_dcca_3gpp_ext_depends
#include "../../subprojects/freeDiameter/extensions/dict_dcca_3gpp/add_avps.c"
#include "../../subprojects/freeDiameter/extensions/dict_dcca_3gpp/dict_dcca_3gpp.c"
#undef fd_ext_init
#undef fd_ext_depends
#pragma GCC diagnostic pop

int fuzz_dict_dcca_3gpp(void)
{
    return fuzz_dict_dcca_3gpp_ext_init(
            FD_PROJECT_VERSION_MAJOR, FD_PROJECT_VERSION_MINOR, NULL);
}
