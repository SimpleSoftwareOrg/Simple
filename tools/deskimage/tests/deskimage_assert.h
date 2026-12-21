#ifndef TOOLS_DESKIMAGE_TESTS_DESKIMAGE_ASSERT_H
#define TOOLS_DESKIMAGE_TESTS_DESKIMAGE_ASSERT_H

#include "ctest/ctest.h"
#include "tools/deskimage/tests/deskimage_kit.h"

void deskimage_assert_nftables(ctest_t *test, const char *text, const char *resolver_text);
void deskimage_assert_dnsmasq(ctest_t *test, const char *text, const deskimage_assert_hosts *hosts,
                              const char *upstream_text);
void deskimage_assert_counter(ctest_t *test, const char *text);
bool deskimage_assert_contains(const char *text, const char *needle);
uint32_t deskimage_assert_count(const char *text, const char *needle);

#endif
