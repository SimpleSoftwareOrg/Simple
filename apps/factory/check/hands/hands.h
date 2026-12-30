#ifndef APPS_FACTORY_CHECK_HANDS_HANDS_H
#define APPS_FACTORY_CHECK_HANDS_HANDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/factory/app/factory_programs.h"
#include "lib/drv/proc/proc.h"
#include "lib/mod/proc/catalog/proc_catalog.h"

enum {
    HANDS_BLOCKS_MAX = 4096,
    HANDS_VALS_MAX = PROCD_TEMPLATES_MAX,
    HANDS_ARGS_MAX = PROCD_ARGV_MAX,
    HANDS_ENV_MAX = PROCD_ENV_MAX,
    HANDS_POOL_BYTES = 8388608,
    HANDS_TEXT_BYTES = PROCD_TEXT_BYTES,
    HANDS_DIFF_LIMIT = 200,
    HANDS_UINT_DIGITS = 20,
    HANDS_DIGEST_HEX = 16,
    HANDS_ESCAPE_HIGH = 2,
    HANDS_ESCAPE_LOW = 3,
    HANDS_ESCAPE_BYTES = 4,
    HANDS_SET_COUNT = 2
};

typedef enum hands_exit {
    HANDS_EXIT_OK = 0,
    HANDS_EXIT_DIFF = 1,
    HANDS_EXIT_ERROR = 2,
    HANDS_EXIT_USAGE = 3
} hands_exit;

typedef enum hands_reason {
    HANDS_OK = 0,
    HANDS_UNKNOWN_PROGRAM = 1,
    HANDS_WRONG_COUNT = 2,
    HANDS_WRONG_VALUE = 3,
    HANDS_WRONG_FORM = 4
} hands_reason;

typedef enum hands_read_rc {
    HANDS_READ_OK = 0,
    HANDS_READ_FORMAT,
    HANDS_READ_LIMIT,
    HANDS_READ_TRUNCATED
} hands_read_rc;

typedef struct hands_span {
    uint32_t offset;
    uint32_t len;
} hands_span;

typedef struct hands_block {
    uint64_t seq;
    uint64_t times;
    uint64_t key_hash;
    uint64_t mem_default_bytes;
    uint64_t cpu_default_ms;
    uint64_t nproc_limit;
    hands_span program;
    hands_span set_name;
    hands_span values[HANDS_VALS_MAX];
    hands_span args[HANDS_ARGS_MAX];
    hands_span envs[HANDS_ENV_MAX];
    hands_span env_digests[HANDS_ENV_MAX];
    uint32_t val_count;
    uint32_t arg_count;
    uint32_t env_count;
    uint8_t reason;
    uint8_t credential;
    uint8_t untrusted;
    uint8_t reserved;
} hands_block;

typedef struct hands_list {
    uint32_t block_count;
    uint32_t pool_used;
    hands_block blocks[HANDS_BLOCKS_MAX];
    char pool[HANDS_POOL_BYTES];
} hands_list;

typedef struct hands_compare_work {
    uint8_t matched[HANDS_BLOCKS_MAX];
} hands_compare_work;

typedef struct hands_filled {
    uint64_t mem_default_bytes;
    uint64_t cpu_default_ms;
    uint64_t nproc_limit;
    uint32_t arg_count;
    uint32_t env_count;
    uint32_t val_count;
    uint8_t untrusted;
    uint8_t reserved[3];
    size_t used;
    size_t val_lens[HANDS_VALS_MAX];
    const char *val_src[HANDS_VALS_MAX];
    char *argv[HANDS_ARGS_MAX];
    char *envp[HANDS_ENV_MAX + 1];
    char *vals[HANDS_VALS_MAX];
    char text[PROCD_RUN_TEXT];
} hands_filled;

typedef struct hands_wish {
    const char *program;
    uint32_t program_bytes;
    uint32_t arg_count;
    uint32_t args_bytes;
    const char *args;
    const char *work_root;
    uint64_t run_id;
    bool normalize_run;
} hands_wish;

typedef struct hands_compare_counts {
    uint32_t same;
    uint32_t different;
    uint32_t only_old;
    uint32_t only_new;
    uint32_t not_compared;
    uint32_t lines;
} hands_compare_counts;

__attribute__((warn_unused_result)) bool hands_ident_ok(const char *text, size_t len);
__attribute__((warn_unused_result)) bool hands_uint_ok(const char *text, size_t len);
__attribute__((warn_unused_result)) bool hands_path_ok(const char *text, size_t len);
__attribute__((warn_unused_result)) size_t hands_decimal(uint64_t value, char *out);
__attribute__((warn_unused_result)) bool hands_default_programs(factory_programs *programs);
__attribute__((warn_unused_result)) bool hands_programs_set(uint32_t index, factory_programs *programs, const char **name);
__attribute__((warn_unused_result)) const factory_programs_spec *hands_base_spec(uint32_t index);
__attribute__((warn_unused_result)) const char *hands_work_root(void);
__attribute__((warn_unused_result)) const procd_program *hands_find_program(const procd_program *rows, uint32_t count, const char *name, size_t len);
__attribute__((warn_unused_result)) hands_reason hands_fill_row(const procd_program *row, const hands_wish *wish, hands_filled *out);
__attribute__((warn_unused_result)) bool hands_env_name(const char *pair, size_t len, size_t *name_len);
__attribute__((warn_unused_result)) bool hands_env_digest(const char *pair, size_t len, size_t name_len, char out[HANDS_DIGEST_HEX]);

__attribute__((warn_unused_result)) const char *hands_reason_text(uint8_t reason);
__attribute__((warn_unused_result)) uint32_t hands_u32_of(size_t value);
void hands_list_reset(hands_list *list);
__attribute__((warn_unused_result)) bool hands_pool_put(hands_list *list, const char *src, size_t len, hands_span *out);
__attribute__((warn_unused_result)) const char *hands_span_ptr(const hands_list *list, hands_span span);
__attribute__((warn_unused_result)) bool hands_span_equal(const hands_list *first, hands_span span_one, const hands_list *second, hands_span span_two);
__attribute__((warn_unused_result)) uint64_t hands_block_hash(const hands_list *list, const hands_block *block);
__attribute__((warn_unused_result)) bool hands_block_same_key(const hands_list *first, const hands_block *one, const hands_list *second,
                                                              const hands_block *two);
__attribute__((warn_unused_result)) bool hands_block_same_dedup(const hands_list *list, const hands_block *one, const hands_block *two);

typedef struct hands_text_view {
    const char *data;
    size_t len;
} hands_text_view;

void hands_put_escaped(FILE *out, const char *src, size_t len, bool escape_space);
__attribute__((warn_unused_result)) bool hands_write_escaped(FILE *out, const char *src, size_t len, bool escape_space);
__attribute__((warn_unused_result)) size_t hands_escape_step(const char *src, size_t left, bool escape_space);
__attribute__((warn_unused_result)) bool hands_match_hex(unsigned char byte, const char *encoded, size_t enc_len, size_t *enc_pos);
__attribute__((warn_unused_result)) bool hands_write_list(const hands_list *list, char *out, size_t cap, size_t *used);
__attribute__((warn_unused_result)) bool hands_write_stream(const hands_list *list, FILE *out);
__attribute__((warn_unused_result)) hands_read_rc hands_read_list(const char *data, size_t size, hands_list *list);

__attribute__((warn_unused_result)) uint32_t hands_compare(const hands_list *old_list, const hands_list *new_list, hands_compare_work *work, FILE *out);

#endif
