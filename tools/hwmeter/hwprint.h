#ifndef TOOLS_HWMETER_HWPRINT_H
#define TOOLS_HWMETER_HWPRINT_H

#include "tools/hwmeter/hwloop.h"

enum { HWPRINT_DONE = 0, HWPRINT_BROKEN = 1, HWPRINT_REFUSED = 2 };

int hwprint_end(const hwloop *loop, int code, const char *reason);
int hwprint_start(hwloop *loop, const char *machine, const char *groups);
int hwprint_main(int count, char **arguments, hwloop *loop);

#endif
