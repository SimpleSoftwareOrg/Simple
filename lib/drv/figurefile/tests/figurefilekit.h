#ifndef LIB_DRV_FIGUREFILE_TESTS_FIGUREFILEKIT_H
#define LIB_DRV_FIGUREFILE_TESTS_FIGUREFILEKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/figurefile/figurefile.h"

enum { FIGUREFILEKIT_WALL_S = 1800000000, FIGUREFILEKIT_TEXT = 70000, FIGUREFILEKIT_FIRST = 64 };

typedef struct figurefilekit_taken {
    uint32_t count;
    uint32_t file;
    uint32_t rows;
    uint32_t columns;
    int64_t written_ms;
    char first[FIGUREFILEKIT_FIRST];
} figurefilekit_taken;

extern figurefile figurefilekit_files;
extern figurefilekit_taken figurefilekit_last;
extern const char *figurefilekit_while_read;
extern uint32_t figurefilekit_reads;
extern uint32_t figurefilekit_cut;

void figurefilekit_reset(void);
__attribute__((warn_unused_result)) bool figurefilekit_begin(uint32_t count);
__attribute__((warn_unused_result)) figurefile_config figurefilekit_config(uint32_t count);
void figurefilekit_move(uint32_t file, const char *text);
void figurefilekit_write(uint32_t file, const char *text);
void figurefilekit_remove(uint32_t file);
void figurefilekit_put_back(uint32_t file);
void figurefilekit_link(uint32_t file);
void figurefilekit_refuse_read(uint32_t file, int64_t refusal);
void figurefilekit_pass(uint64_t milliseconds);
void figurefilekit_wall_set(int64_t seconds);
void figurefilekit_looks(uint32_t count);
__attribute__((warn_unused_result)) figurefile_report figurefilekit_report(uint32_t file);

#endif
