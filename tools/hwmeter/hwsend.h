#ifndef TOOLS_HWMETER_HWSEND_H
#define TOOLS_HWMETER_HWSEND_H

#include "lib/drv/measureout/measureout.h"
#include "tools/hwmeter/hwevent.h"
#include "tools/hwmeter/hwprint.h"

enum { HWSEND_SOURCE = 1, HWSEND_FAST_MS = 100, HWSEND_FAST_MOST_S = 1800, HWSEND_HEARD_BYTES = 64, HWSEND_WISHES = 4 };

typedef struct hwsend {
    hwloop *loop;
    const qmp_sys *sys;
    void *sys_context;
    int64_t fast_until_ms;
    measureout out;
    hwevent event;
    char heard[HWSEND_HEARD_BYTES];
    unsigned char buffer[MEASUREOUT_BUFFER_BYTES];
} hwsend;

int hwsend_main(int count, char **arguments, hwsend *send);

#endif
