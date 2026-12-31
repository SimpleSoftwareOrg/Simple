#ifndef TOOLS_EVENTCOPY_SRC_EC_INTERNAL_H
#define TOOLS_EVENTCOPY_SRC_EC_INTERNAL_H

#include <signal.h>
#include <stdio.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/fmt/sha256/sha256_steps.h"
#include "tools/eventcopy/eventcopy.h"
#include "tools/machinewatch/timerkit.h"

enum {
    EC_CHUNK = 65536,
    EC_SCAN_PIECE = 900000,
    EC_SCAN_OVERLAP = 4096,
    EC_SCAN_TIMEOUT_S = 120,
    EC_PROVE_TIMEOUT_S = 300,
    EC_ROOM_TIMEOUT_S = 3600,
    EC_ASIDE_MOST = 5,
    EC_LOG_MOST = 1048576,
    EC_BLOB_MOST = 536870912,
    EC_JSON_ROOM = 16384,
    EC_MAX_ARGV = 64,
    EC_WORD_ROOM = 4096
};

typedef struct ec_blob_list {
    uint8_t ids[EC_MAX_BLOBS][SHA256_BYTES];
    uint32_t count;
} ec_blob_list;

typedef struct ec_ask_msg {
    uint64_t have;
    char sum[EC_HEX_BYTES];
    ec_blob_list blobs;
} ec_ask_msg;

typedef struct ec_cmd_vec {
    char storage[EC_WORD_ROOM];
    core_str_t items[EC_MAX_ARGV];
    char *argv[EC_MAX_ARGV + 1];
    uint32_t count;
} ec_cmd_vec;

int32_t ec_in_fd(const ec_options *opts);
int32_t ec_out_fd(const ec_options *opts);
void ec_hex_of(const uint8_t digest[SHA256_BYTES], char out[EC_HEX_BYTES]);
bool ec_hex_to_bytes(const char *hex, uint8_t out[SHA256_BYTES]);
int32_t ec_list_blobs(const char *dir, ec_blob_list *list, char *err);
void ec_blob_sort(ec_blob_list *list);
bool ec_blob_contains(const ec_blob_list *list, const uint8_t target[SHA256_BYTES]);
bool ec_write_ask(int32_t desc, const ec_ask_msg *msg, char *err);
bool ec_read_ask(int32_t desc, ec_ask_msg *msg, char *err);
void ec_reset_reader(void);
bool ec_read_line(int32_t desc, char *buf, size_t cap, size_t *len_out);
bool ec_read_stream(int32_t desc, void *data, size_t len);
bool ec_hash_fd(int32_t desc, uint64_t size, sha256_steps *steps);
bool ec_hash_prefix(const char *path, uint64_t size, uint8_t digest[SHA256_BYTES]);
bool ec_parse_json(char *text, size_t len, const json_value_t **root);
bool ec_send_json(int32_t desc, core_buf_t *buf);
int64_t ec_now_epoch(const ec_options *opts);
void ec_now_stamp(const ec_options *opts, char out[32]);
bool ec_split_cmd(const char *cmd, ec_cmd_vec *vec);
bool ec_program_digest(const char *cmd, char out[EC_HEX_BYTES]);
bool ec_run_prove(const char *cmd, const char *folder, ec_proof *out);
bool ec_scan_buffer(const ec_options *opts, const unsigned char *data, size_t len);
void ec_clear_room(const ec_options *opts);
void ec_remove_run_dir(const char *dir, bool quiet);
int32_t ec_open_temp_in(const char *room, char *out_path, size_t cap);
bool ec_make_temp_dir(const char *room, char *out_path, size_t cap);
bool ec_good_from_status(const char *home, char out[64]);
bool ec_home_have(const char *home, uint64_t *have_out);

#endif
