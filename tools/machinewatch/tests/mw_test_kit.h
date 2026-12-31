#ifndef TOOLS_MACHINEWATCH_TESTS_MW_TEST_KIT_H
#define TOOLS_MACHINEWATCH_TESTS_MW_TEST_KIT_H

#include "tools/machinewatch/machinewatch.h"
#include "tools/machinewatch/src/mw_internal.h"

enum { MWK_NOW_S = 1800000000, MWK_UPTIME_S = 1000000, MWK_DIR_MODE = 0700 };

typedef struct mwk_proc_spec {
    int32_t pid;
    const char *comm;
    const char *cmdline;
    size_t cmd_len;
    double age_s;
    double spent_s;
} mwk_proc_spec;

extern mw_ctx mwk_ctx;
extern char mwk_room[MW_PATH_ROOM];
extern char mwk_proc[MW_PATH_ROOM];
extern char mwk_state[MW_PATH_ROOM];
extern char mwk_log[MW_PATH_ROOM];
extern char mwk_buf[MW_LOOK_ROOM];

void mwk_put_bytes(const char *path, const char *data, size_t len);
void mwk_put_text(const char *path, const char *text);
bool mwk_setup(const char *tag);
void mwk_add_proc(const mwk_proc_spec *spec);
bool mwk_look(const char *rules, double now_s);
void mwk_write_told(const char *name, int64_t at_s, const char *body, uint32_t count);
int32_t mwk_gather(const char *rules, int64_t now_s);
void mwk_clear_log(void);
uint32_t mwk_count_substr(const char *hay, const char *needle);

#endif
