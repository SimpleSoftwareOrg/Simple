#ifndef LIB_FMT_RELPLAN_TESTS_RELPLAN_KIT_H
#define LIB_FMT_RELPLAN_TESTS_RELPLAN_KIT_H

#include "lib/fmt/relplan/relplan.h"

#define RELPLAN_EXAMPLE                                                              \
    "relplan 1\n"                                                                    \
    "step shadow wait 2h answers 500\n"                                              \
    "step person\n"                                                                  \
    "step share country=826 answers 500 good errors=order.refused max=1.2 cases=300\n" \
    "step share 10% yes\n"                                                           \
    "step share 50% wait 1d good\n"                                                  \
    "step all wait 1d good\n"                                                        \
    "step attach\n"                                                                  \
    "end\n"

#endif
