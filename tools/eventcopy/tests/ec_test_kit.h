#ifndef TOOLS_EVENTCOPY_TESTS_EC_TEST_KIT_H
#define TOOLS_EVENTCOPY_TESTS_EC_TEST_KIT_H

#include "tools/eventcopy/eventcopy.h"
#include "tools/eventcopy/src/ec_internal.h"

enum { ECK_NOW_S = 1800000000 };

extern char eck_room[EC_PATH_ROOM];
extern char eck_src[EC_PATH_ROOM];
extern char eck_home[EC_PATH_ROOM];
extern char eck_prove[EC_PATH_ROOM];
extern char eck_scan[EC_PATH_ROOM];
extern char eck_buf[EC_LINE_ROOM];

void eck_put_bytes(const char *path, const char *data, size_t len);
void eck_put_text(const char *path, const char *text);
void eck_put_script(const char *path, const char *text);
bool eck_setup(const char *tag);
void eck_put_events(const char *data, size_t len);
bool eck_add_blob(const char *data, size_t len, char hex_out[EC_HEX_BYTES]);
bool eck_add_named_blob(const char *name, const char *data, size_t len);
void eck_init_opts(ec_options *opts, const char *folder, bool with_scan);
int32_t eck_run_pair(ec_options *give_opts, ec_options *take_opts);
int32_t eck_copy(bool with_scan);
int32_t eck_run_raw_take(const char *msg, size_t len);
bool eck_read_status(char *out, size_t cap);
bool eck_read_copied(char *out, size_t cap, size_t *len_out);
uint32_t eck_count_prefix(const char *dir, const char *prefix);

#endif
