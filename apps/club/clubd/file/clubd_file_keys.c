#include "apps/club/clubd/file/clubd_file_keys.h"

#include "apps/club/app/club_posting.h"
#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_keys_events.h"
#include "apps/club/clubd/keys_page.h"
#include "apps/club/clubd/keys_script.h"
#include "apps/club/clubd/keys_shell.h"
#include "apps/club/clubd/keys_style.h"
#include "systems/posting/channels/catalog/channels_keys.h"
#include "systems/posting/system/posting_file.h"
#include "systems/posting/system/posting_system.h"

static const keyserve_asks_ops clubd_file_keys_asks_ops = {
    .owner = posting_key_owner, .known = posting_key_change, .page = posting_key_page};

static const keyserve_events_ops clubd_file_keys_events_ops = {
    .changed = clubd_key_changed, .page = clubd_key_page_event, .valid = clubd_key_event_valid};

const root_key_page clubd_file_key_page = {
    .rules = posting_key_rules,
    .asks = {.context = &posting_file_system, .ops = &clubd_file_keys_asks_ops},
    .events = {.system = CLUB_POSTING,
               .changed_kind = CHANNELS_KEY_CHANGED,
               .page_kind = CHANNELS_KEY_PAGE,
               .ops = &clubd_file_keys_events_ops},
    .page = {.bytes = clubd_keys_page, .len = CLUBD_KEYS_PAGE_BYTES},
    .script = {.bytes = clubd_keys_script, .len = CLUBD_KEYS_SCRIPT_BYTES},
    .style = {.bytes = clubd_keys_style, .len = CLUBD_KEYS_STYLE_BYTES},
    .screen = {.context = &posting_file_system, .write = clubd_key_screen},
    .shell = {.bytes = clubd_keys_shell, .len = CLUBD_KEYS_SHELL_BYTES},
};
