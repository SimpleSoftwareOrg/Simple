#ifndef LIB_IO_MARKPAGE_MARKPAGE_H
#define LIB_IO_MARKPAGE_MARKPAGE_H

#include <stdbool.h>
#include <stdint.h>

enum { MARKPAGE_BYTES = 4096, MARKPAGE_NOTE_BYTES = 256 };

typedef struct markpage {
    unsigned char *bytes;
    uint64_t number;
    bool mapped;
} markpage;

bool markpage_open(markpage *page, const char *path);
void markpage_sim(markpage *page, unsigned char memory[MARKPAGE_BYTES]);
bool markpage_put(void *context, const void *bytes, uint32_t count);
uint32_t markpage_get(void *context, void *bytes, uint32_t cap);
void markpage_close(markpage *page);

#endif
