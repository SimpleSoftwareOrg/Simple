#ifndef APPS_CLUB_CLUBD_TESTS_PAGE_PRESS_ASK_KIT_H
#define APPS_CLUB_CLUBD_TESTS_PAGE_PRESS_ASK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/pageserve/pageserve.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    PAGE_ASK_HASH_HEX = EDITORIAL_HASH_BYTES * 2,
    PAGE_ASK_NUMBER_HEX = 32,
    PAGE_ASK_BODY_MAX = 1024,
    PAGE_ASK_ARGS_MAX = 16384,
    PAGE_ASK_BAD_COUNT = 9999,
    PAGE_ASK_WAIT_MS = 1500,
    PAGE_ASK_LIFE_MS = 300000
};

extern const char page_ask_on_lines[];
extern const char page_ask_off_lines[];
extern const char page_ask_no_question[];
extern const char page_ask_no_button[];
extern const char page_ask_unknown[];
extern char page_ask_number[PAGE_ASK_NUMBER_HEX + 1];
extern char page_ask_hash[PAGE_ASK_HASH_HEX + 1];
extern uint64_t page_ask_clock_ms;
extern uint8_t page_ask_random_seed;
extern bool page_ask_random_fail;
extern bool page_ask_random_repeats;

void page_ask_install_ports(void);
void page_ask_pass(uint64_t millis);
__attribute__((warn_unused_result)) bool page_ask_start(const char *lines);
__attribute__((warn_unused_result)) bool page_ask_start_with_viewer(const char *lines);
__attribute__((warn_unused_result)) bool page_ask_compute_hash(const char *post_hex, char out_hex[PAGE_ASK_HASH_HEX + 1]);
__attribute__((warn_unused_result)) bool page_ask_format_tap(const char *post_hex, const char *seen_hex, char out[PAGE_ASK_BODY_MAX]);
__attribute__((warn_unused_result)) bool page_ask_format_one(const char *kind, const char *number_hex, char out[PAGE_ASK_BODY_MAX]);
__attribute__((warn_unused_result)) uint16_t page_ask_send(const char *body, const char *token_name);
__attribute__((warn_unused_result)) uint16_t page_ask_tap_post(const char *post_hex, const char *seen_hex, const char *token_name);
__attribute__((warn_unused_result)) uint16_t page_ask_yes(const char *number_hex, const char *token_name);
__attribute__((warn_unused_result)) uint16_t page_ask_no(const char *number_hex, const char *token_name);
__attribute__((warn_unused_result)) uint16_t page_ask_next(const char *number_hex, const char *token_name);
__attribute__((warn_unused_result)) bool page_ask_read_number(char out_hex[PAGE_ASK_NUMBER_HEX + 1]);
__attribute__((warn_unused_result)) uint32_t page_ask_in_log(uint16_t kind);
__attribute__((warn_unused_result)) bool page_ask_post_state(const char *post_hex, uint8_t *state);
__attribute__((warn_unused_result)) bool page_ask_edit_text(const char *post_hex, const char *text);
__attribute__((warn_unused_result)) bool page_ask_compose(const char *key, const char *text, char out_id[POSTS_KIT_DIGITS + 1]);
typedef struct page_ask_direct_args {
    const char *number_hex;
    char *out;
    uint64_t ticket;
    uint32_t person;
    uint32_t cap;
} page_ask_direct_args;

__attribute__((warn_unused_result)) bool page_ask_fill_open_presses(uint32_t count);
__attribute__((warn_unused_result)) bool page_ask_hold_person_press(uint32_t person);
__attribute__((warn_unused_result)) pageserve_step page_ask_direct_yes(const page_ask_direct_args *args);

#endif
