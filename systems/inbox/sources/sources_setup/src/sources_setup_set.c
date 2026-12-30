#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

enum { FLAG_TELEGRAM = 0, FLAG_REVIEWS = 1, FLAG_HOOKS = 2, FLAG_MAIL = 3 };

static const char *const sources_setup_empty_keys[] = {"source"};
static const char *const sources_setup_set_keys[] = {
    "source", "enabled", "period_s", "timeout_s", "limit",
    "cold_start_days", "account_id", "location_id", "dm_window_s", "comment_window_s", "rate_per_hour", "max_text_bytes"};

typedef struct sources_setup_bound {
    const char *name;
    const char *message;
    uint64_t low;
    uint64_t high;
} sources_setup_bound;

uint8_t sources_setup_channel_of(uint8_t source_id) {
    if (source_id == SOURCES_SETUP_SRC_TELEGRAM) return SOURCES_CHANNEL_TELEGRAM;
    if (source_id == SOURCES_SETUP_SRC_REVIEWS) return SOURCES_CHANNEL_REVIEWS;
    if (source_id == SOURCES_SETUP_SRC_HOOKS) return SOURCES_CHANNEL_PAGE_MESSAGE;
    if (source_id == SOURCES_SETUP_SRC_SUBMIT) return SOURCES_CHANNEL_MAIL;
    return 0U;
}

static uint32_t sources_setup_flag_index(uint8_t channel) {
    if (channel == SOURCES_CHANNEL_TELEGRAM) return FLAG_TELEGRAM;
    if (channel == SOURCES_CHANNEL_REVIEWS) return FLAG_REVIEWS;
    if (channel == SOURCES_CHANNEL_PAGE_MESSAGE) return FLAG_HOOKS;
    if (channel == SOURCES_CHANNEL_MAIL) return FLAG_MAIL;
    return SOURCES_SETUP_FLAGS_COUNT;
}

bool sources_setup_source_enabled(const sources_setup_config_book *config, uint8_t channel) {
    uint32_t slot = sources_setup_flag_index(channel);
    if (config == NULL || slot >= SOURCES_SETUP_FLAGS_COUNT) return false;
    return config->disabled[slot] == 0U;
}

void sources_setup_config_on_enabled(void *state, const ev_head *head, const sources_source_enabled_set *event) {
    sources_setup_config_book *config = state;
    uint32_t slot;
    (void)head;
    if (config == NULL || event == NULL || event->enabled > 1U) return;
    if (!sources_setup_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = sources_setup_flag_index(event->channel);
    if (slot < SOURCES_SETUP_FLAGS_COUNT) config->disabled[slot] = event->enabled == 0U ? 1U : 0U;
}

void sources_setup_config_on_submit(void *state, const ev_head *head, const sources_submit_settings *event) {
    sources_setup_config_book *config = state;
    (void)head;
    if (config == NULL || event == NULL || event->worker_count == 0U) return;
    if (event->worker_count > SOURCES_SUBMIT_WORKERS_MAX) return;
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        memcpy(config->saved_workers[index], event->workers + index * SOURCES_HASH_BYTES, SOURCES_HASH_BYTES);
    }
    config->saved_worker_count = event->worker_count;
}

static bool sources_setup_opt_bound(sources_setup_run *run, const sources_setup_bound *spec,
                                    uint64_t *target, bool *given) {
    if (!sources_setup_read_u64_opt(run, spec->name, target, given)) return false;
    if (*given && (*target < spec->low || *target > spec->high)) {
        sources_setup_reply(run, spec->message, 1U, SOURCES_SETUP_AUDIT_INVALID);
        return false;
    }
    return true;
}

static void sources_setup_put_kv(sources_setup_writer *writer, const char *key, uint64_t value) {
    sources_setup_put_cstr(writer, key);
    sources_setup_put_u64(writer, value);
}

static void sources_setup_write_reviews(sources_setup_writer *writer, const sources_setup_run *run) {
    sources_reviews_settings rev_cfg = {0};
    reviews_shared_target numbers;
    reviews_in_poll_settings(run->reviews, &rev_cfg);
    sources_setup_put_kv(writer, "},\"reviews\":{\"enabled\":",
                         sources_setup_source_enabled(run->config, SOURCES_CHANNEL_REVIEWS) ? 1U : 0U);
    sources_setup_put_kv(writer, ",\"period_s\":", rev_cfg.period_s);
    sources_setup_put_kv(writer, ",\"cold_start_days\":", rev_cfg.cold_start_days);
    sources_setup_put_kv(writer, ",\"numbers_set\":", reviews_in_target(run->reviews, &numbers) ? 1U : 0U);
    sources_setup_put_cstr(writer, "}");
}

static void sources_setup_write_poll(sources_setup_writer *writer, const sources_setup_run *run) {
    sources_settings_set tg_cfg;
    memset(&tg_cfg, 0, sizeof tg_cfg);
    telegram_in_poll_settings(run->telegram, &tg_cfg);
    sources_setup_put_kv(writer, "{\"telegram\":{\"enabled\":",
                         sources_setup_source_enabled(run->config, SOURCES_CHANNEL_TELEGRAM) ? 1U : 0U);
    sources_setup_put_kv(writer, ",\"period_s\":", tg_cfg.period_s);
    sources_setup_put_kv(writer, ",\"timeout_s\":", tg_cfg.timeout_s);
    sources_setup_put_kv(writer, ",\"limit\":", tg_cfg.limit);
    sources_setup_put_kv(writer, ",\"chats\":", telegram_in_allow_count(run->telegram));
}

static void sources_setup_write_push(sources_setup_writer *writer, const sources_setup_run *run) {
    sources_setup_put_kv(writer, ",\"hooks\":{\"enabled\":",
                         sources_setup_source_enabled(run->config, SOURCES_CHANNEL_PAGE_MESSAGE) ? 1U : 0U);
    sources_setup_put_kv(writer, ",\"dm_window_s\":", hooks_in_dm_window_s(run->hooks));
    sources_setup_put_kv(writer, ",\"comment_window_s\":", hooks_in_comment_window_s(run->hooks));
    sources_setup_put_kv(writer, ",\"accounts\":", hooks_in_account_count(run->hooks));
    sources_setup_put_kv(writer, "},\"submit\":{\"enabled\":",
                         sources_setup_source_enabled(run->config, SOURCES_CHANNEL_MAIL) ? 1U : 0U);
    sources_setup_put_kv(writer, ",\"rate_per_hour\":", submit_ask_rate_limit(run->submit));
    sources_setup_put_kv(writer, ",\"max_text_bytes\":", submit_ask_max_text_bytes(run->submit));
    sources_setup_put_kv(writer, ",\"workers\":", submit_ask_worker_count(run->submit));
    sources_setup_put_kv(writer, ",\"sites\":", submit_ask_site_count(run->submit));
    sources_setup_put_cstr(writer, "}}\n");
}

void sources_setup_handle_settings(sources_setup_run *run) {
    sources_setup_writer writer;
    if (!sources_setup_keys_ok(run, sources_setup_empty_keys, 0U)) return;
    sources_setup_writer_init(&writer, run->scratch->text, sizeof run->scratch->text);
    sources_setup_write_poll(&writer, run);
    sources_setup_write_reviews(&writer, run);
    sources_setup_write_push(&writer, run);
    if (writer.overflow) {
        sources_setup_reply(run, "Error: reply buffer overflow.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    run->scratch->text[writer.used] = '\0';
    sources_setup_reply(run, run->scratch->text, 0U, SOURCES_SETUP_AUDIT_ALLOWED);
}

static bool sources_setup_read_u32_bound(sources_setup_run *run, const sources_setup_bound *spec,
                                         uint32_t *target, bool *any) {
    uint64_t val = 0;
    bool given = false;
    if (!sources_setup_opt_bound(run, spec, &val, &given)) return false;
    if (given && !sources_setup_narrow_u32(val, target)) return false;
    if (given) *any = true;
    return true;
}

static bool sources_setup_read_u16_bound(sources_setup_run *run, const sources_setup_bound *spec,
                                         uint16_t *target, bool *any) {
    uint64_t val = 0;
    bool given = false;
    if (!sources_setup_opt_bound(run, spec, &val, &given)) return false;
    if (given && !sources_setup_narrow_u16(val, target)) return false;
    if (given) *any = true;
    return true;
}

static bool sources_setup_read_u8_bound(sources_setup_run *run, const sources_setup_bound *spec,
                                        uint8_t *target, bool *any) {
    uint64_t val = 0;
    bool given = false;
    if (!sources_setup_opt_bound(run, spec, &val, &given)) return false;
    if (given && !sources_setup_narrow_u8(val, target)) return false;
    if (given) *any = true;
    return true;
}

static bool sources_setup_set_telegram(sources_setup_run *run) {
    static const sources_setup_bound period_b = {"period_s", "Refused: period_s must be between 10 and 86400.\n",
                                                 SOURCES_PERIOD_MIN_S, SOURCES_PERIOD_MAX_S};
    static const sources_setup_bound timeout_b = {"timeout_s", "Refused: timeout_s must be between 0 and 60.\n",
                                                  0U, SOURCES_TIMEOUT_MAX_S};
    static const sources_setup_bound limit_b = {"limit", "Refused: limit must be between 1 and 64.\n",
                                                SOURCES_LIMIT_MIN, SOURCES_LIMIT_MAX};
    sources_settings_set cfg = {0};
    bool any = false;
    telegram_in_poll_settings(run->telegram, &cfg);
    if (!sources_setup_read_u32_bound(run, &period_b, &cfg.period_s, &any)) return false;
    if (!sources_setup_read_u16_bound(run, &timeout_b, &cfg.timeout_s, &any)) return false;
    if (!sources_setup_read_u8_bound(run, &limit_b, &cfg.limit, &any)) return false;
    return !any || sources_setup_emit_settings_set(run->out, &cfg);
}

static bool sources_setup_set_reviews_poll(sources_setup_run *run) {
    static const sources_setup_bound period_b = {
        "period_s", "Refused: period_s must be between 60 and 86400.\n",
        SOURCES_REVIEWS_PERIOD_MIN_S, SOURCES_REVIEWS_PERIOD_MAX_S};
    static const sources_setup_bound cold_b = {
        "cold_start_days", "Refused: cold_start_days must be between 0 and 90.\n", 0U, SOURCES_REVIEWS_COLD_MAX_DAYS};
    sources_reviews_settings cfg = {0};
    bool any = false;
    reviews_in_poll_settings(run->reviews, &cfg);
    if (!sources_setup_read_u32_bound(run, &period_b, &cfg.period_s, &any)) return false;
    if (!sources_setup_read_u16_bound(run, &cold_b, &cfg.cold_start_days, &any)) return false;
    return !any || sources_setup_emit_reviews_settings(run->out, &cfg);
}

static bool sources_setup_set_reviews(sources_setup_run *run) {
    sources_reviews_target target = {0};
    bool named = sources_setup_names_target(run);
    if (named && !sources_setup_read_target(run, &target)) return false;
    if (!sources_setup_set_reviews_poll(run)) return false;
    return !named || sources_setup_emit_reviews_target(run->out, &target);
}

static bool sources_setup_set_hooks(sources_setup_run *run) {
    static const sources_setup_bound dm_b = {
        "dm_window_s", "Refused: dm_window_s must be between 1 and 31536000.\n", 1U, SOURCES_HOOK_WINDOW_MAX_S};
    static const sources_setup_bound cmt_b = {
        "comment_window_s", "Refused: comment_window_s must be between 1 and 31536000.\n",
        1U, SOURCES_HOOK_WINDOW_MAX_S};
    sources_hook_settings head = {.dm_window_s = hooks_in_dm_window_s(run->hooks),
                                  .comment_window_s = hooks_in_comment_window_s(run->hooks)};
    bool any = false;
    uint8_t count = core_at_most_u8(hooks_in_account_count(run->hooks), SOURCES_HOOK_ACCOUNTS_MAX);
    if (!sources_setup_read_u32_bound(run, &dm_b, &head.dm_window_s, &any)) return false;
    if (!sources_setup_read_u32_bound(run, &cmt_b, &head.comment_window_s, &any)) return false;
    if (!any) return true;
    head.account_count = count;
    return sources_setup_send_hooks(run, &head, run->hooks->accounts, count);
}

static void sources_setup_copy_worker_rows(uint8_t dest[SOURCES_SUBMIT_WORKERS_BYTES],
                                           const uint8_t src[SOURCES_SUBMIT_WORKERS_MAX][SOURCES_HASH_BYTES]) {
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        memcpy(dest + index * SOURCES_HASH_BYTES, src[index], SOURCES_HASH_BYTES);
    }
}

static void sources_setup_fill_submit_workers(const sources_setup_run *run, sources_submit_settings *head,
                                              bool enable_given, bool enable_val) {
    bool want_on = enable_given ? enable_val : sources_setup_source_enabled(run->config, SOURCES_CHANNEL_MAIL);
    if (!want_on) {
        head->worker_count = 0U;
        return;
    }
    if (run->submit->worker_count > 0U && run->submit->worker_count <= SOURCES_SUBMIT_WORKERS_MAX) {
        sources_setup_copy_worker_rows(head->workers, run->submit->workers);
        head->worker_count = core_at_most_u8(run->submit->worker_count, SOURCES_SUBMIT_WORKERS_MAX);
    } else if (run->config->saved_worker_count <= SOURCES_SUBMIT_WORKERS_MAX) {
        sources_setup_copy_worker_rows(head->workers, run->config->saved_workers);
        head->worker_count = core_at_most_u8(run->config->saved_worker_count, SOURCES_SUBMIT_WORKERS_MAX);
    }
}

static bool sources_setup_set_submit(sources_setup_run *run, bool enable_given, bool enable_val) {
    static const sources_setup_bound rate_b = {
        "rate_per_hour", "Refused: rate_per_hour must be between 1 and 256.\n", 1U, SOURCES_SUBMIT_RATE_MAX};
    static const sources_setup_bound text_b = {
        "max_text_bytes", "Refused: max_text_bytes must be between 1 and 1048576.\n",
        1U, SOURCES_SUBMIT_TEXT_BYTES_MAX};
    sources_submit_settings head = {.rate_per_hour = submit_ask_rate_limit(run->submit),
                                    .max_text_bytes = submit_ask_max_text_bytes(run->submit)};
    bool any = enable_given;
    uint8_t site_count = 0;
    if (!sources_setup_read_u32_bound(run, &rate_b, &head.rate_per_hour, &any)) return false;
    if (!sources_setup_read_u32_bound(run, &text_b, &head.max_text_bytes, &any)) return false;
    if (!any) return true;
    sources_setup_fill_submit_workers(run, &head, enable_given, enable_val);
    site_count = core_at_most_u8(submit_ask_site_count(run->submit), SOURCES_SUBMIT_SITES_MAX);
    head.site_count = site_count;
    return sources_setup_send_submit(run, &head, run->submit->sites, site_count);
}

static void sources_setup_emit_enabled(sources_setup_run *run, uint8_t source_id, bool en_val) {
    sources_source_enabled_set flag = {.channel = sources_setup_channel_of(source_id),
                                       .enabled = en_val ? 1U : 0U};
    sources_setup_emit_enabled_set(run->out, &flag);
}

static bool sources_setup_set_any(sources_setup_run *run, uint8_t source_id, bool en_given, bool en_val) {
    if (source_id == SOURCES_SETUP_SRC_REVIEWS) return sources_setup_set_reviews(run);
    if (sources_setup_names_target(run)) {
        sources_setup_reply(run, "Refused: account_id and location_id belong to the source reviews.\n", 1U,
                            SOURCES_SETUP_AUDIT_INVALID);
        return false;
    }
    if (source_id == SOURCES_SETUP_SRC_TELEGRAM) return sources_setup_set_telegram(run);
    if (source_id == SOURCES_SETUP_SRC_HOOKS) return sources_setup_set_hooks(run);
    return sources_setup_set_submit(run, en_given, en_val);
}

static void sources_setup_apply_set(sources_setup_run *run, uint8_t source_id, bool en_given, bool en_val) {
    if (!sources_setup_set_any(run, source_id, en_given, en_val)) {
        if (!run->replied) {
            sources_setup_reply(run, "Refused: invalid source setting.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        }
        return;
    }
    if (en_given) sources_setup_emit_enabled(run, source_id, en_val);
    if ((en_given && en_val) || sources_setup_names_target(run)) {
        clock_wake wake = {.after_s = 1U, .from_s = 0U};
        sources_setup_emit_wake(run->out, &wake);
    }
    run->viewed->items = 1U;
    sources_setup_reply(run, "Updated source settings.\n", 0U, SOURCES_SETUP_AUDIT_ALLOWED);
}

void sources_setup_handle_source_set(sources_setup_run *run) {
    uint8_t source_id = 0;
    bool en_given = false;
    bool en_val = false;
    if (!sources_setup_keys_ok(run, sources_setup_set_keys,
                               sizeof sources_setup_set_keys / sizeof sources_setup_set_keys[0])) return;
    if (!sources_setup_read_source(run, &source_id)) {
        sources_setup_reply(run, "Refused: invalid source name.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    if (!sources_setup_read_bool_opt(run, "enabled", &en_val, &en_given)) {
        sources_setup_reply(run, "Refused: enabled must be a boolean.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    run->viewed->subject[0] = sources_setup_channel_of(source_id);
    sources_setup_apply_set(run, source_id, en_given, en_val);
}
