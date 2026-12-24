#ifndef LIB_EDGE_PASSKEYCHECK_TESTS_PASSKEYCHECK_EXPECT_H
#define LIB_EDGE_PASSKEYCHECK_TESTS_PASSKEYCHECK_EXPECT_H

#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_kit.h"

void passkeycheck_expect_touch(ctest_t *test, const passkeycheck_wish *wish, passkeycheck_code wanted);

void passkeycheck_expect_new(ctest_t *test, const passkeycheck_wish *wish, passkeycheck_code wanted);

#endif
