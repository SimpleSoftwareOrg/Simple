#ifndef TOOLS_HWMETER_HWNET_H
#define TOOLS_HWMETER_HWNET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/hwline/hwline.h"
#include "tools/hwmeter/hwread.h"

enum { HWNET_MAX = 256, HWNET_NAME_MAX = 16 };

typedef struct hwnet_card {
    char name[HWNET_NAME_MAX];
    uint64_t in_bytes;
    uint64_t out_bytes;
    bool real;
} hwnet_card;

typedef struct hwnet_shot {
    hwnet_card card[HWNET_MAX];
    uint32_t cards;
    int64_t size_kib;
    bool known;
} hwnet_shot;

void hwnet_read(hwread *reader, hwnet_shot *shot);
void hwnet_fill(const hwnet_shot *before, const hwnet_shot *after, hwline *line);

#endif
