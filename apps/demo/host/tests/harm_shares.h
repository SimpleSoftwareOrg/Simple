#ifndef APPS_DEMO_HOST_TESTS_HARM_SHARES_H
#define APPS_DEMO_HOST_TESTS_HARM_SHARES_H

#include <stdint.h>

__attribute__((warn_unused_result)) const char *harm_kill(uint32_t first);
__attribute__((warn_unused_result)) const char *harm_stop(uint32_t first);
__attribute__((warn_unused_result)) const char *harm_fail(uint32_t first);
__attribute__((warn_unused_result)) const char *harm_fail_and_give_way(uint32_t first);
__attribute__((warn_unused_result)) const char *harm_full(uint32_t first);

#endif
