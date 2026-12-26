#ifndef TOOLS_HWMETER_TESTS_HWTREE_H
#define TOOLS_HWMETER_TESTS_HWTREE_H

#include "tools/hwmeter/hwread.h"

extern const hwread_ops hwtree_ops;

void hwtree_host(void);
void hwtree_container(void);
void hwtree_put(const char *path, const char *text);
void hwtree_fail(const char *path, int64_t error);
void hwtree_drop(const char *prefix);
void hwtree_cut(const char *path, size_t length);
void hwtree_space(const char *path, hwspace space);
uint32_t hwtree_reads(const char *path);

#endif
