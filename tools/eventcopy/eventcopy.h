#ifndef TOOLS_EVENTCOPY_EVENTCOPY_H
#define TOOLS_EVENTCOPY_EVENTCOPY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    EC_DONE = 0,
    EC_FAILED = 1,
    EC_USAGE = 2,
    EC_LOCKED = 3,
    EC_PATH_ROOM = 1024,
    EC_ERR_ROOM = 512,
    EC_LINE_ROOM = 4096,
    EC_HEX_BYTES = 65,
    EC_MAX_SCANS = 16,
    EC_MAX_BLOBS = 262144,
    EC_BLOB_LEN = 64,
    EC_AGE_DEFAULT = 1800,
    EC_JOIN_DEFAULT = 540
};

typedef struct ec_proof {
    bool valid;
    uint64_t records;
    uint64_t torn;
    uint64_t skipped;
    char digest[EC_HEX_BYTES];
} ec_proof;

typedef struct ec_options {
    const char *folder;
    const char *room;
    const char *prove;
    const char *settings;
    const char *scans[EC_MAX_SCANS];
    uint32_t scan_count;
    int64_t most_age_s;
    int64_t now_s;
    bool has_now;
    bool custom_fds;
    int32_t in_fd;
    int32_t out_fd;
    bool quiet_stderr;
    char error[EC_ERR_ROOM];
} ec_options;

int32_t ec_cmd_give(ec_options *opts);
int32_t ec_cmd_take(ec_options *opts);
int32_t ec_cmd_join(ec_options *opts);
int32_t ec_cmd_age(ec_options *opts);
int32_t ec_cmd_check(ec_options *opts);
bool ec_parse_most(const char *text, int64_t *out);

#endif
