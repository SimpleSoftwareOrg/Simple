#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

static const char *const sources_setup_caller_keys[] = {
    "source", "person", "site", "product", "account_hash", "chat_hash"};

typedef struct sources_setup_hook_req {
    uint8_t hash[SOURCES_HASH_BYTES];
    uint8_t product;
    bool add;
    uint8_t reserved[6];
} sources_setup_hook_req;

bool sources_setup_send_hooks(const sources_setup_run *run, const sources_hook_settings *head,
                              const hooks_in_account_slot *accounts, uint8_t account_count) {
    uint32_t tail_bytes = (uint32_t)account_count * SOURCES_HOOK_ACCOUNT_BYTES;
    unsigned char *tail = sources_setup_emit_hook_settings(run->out, head, tail_bytes);
    if (tail == NULL) return false;
    for (uint8_t index = 0; index < account_count; index++) {
        sources_hook_account row;
        memset(&row, 0, sizeof row);
        memcpy(row.account_hash, accounts[index].account_hash, SOURCES_HASH_BYTES);
        row.product = accounts[index].product;
        memcpy(tail + (uint32_t)index * SOURCES_HOOK_ACCOUNT_BYTES, &row, sizeof row);
    }
    ev_commit(run->out);
    return true;
}

bool sources_setup_send_submit(const sources_setup_run *run, const sources_submit_settings *head,
                               const submit_ask_site_slot *sites, uint8_t site_count) {
    uint32_t tail_bytes = (uint32_t)site_count * SOURCES_SUBMIT_SITE_BYTES;
    unsigned char *tail = sources_setup_emit_submit_settings(run->out, head, tail_bytes);
    if (tail == NULL) return false;
    for (uint8_t index = 0; index < site_count; index++) {
        sources_submit_site row;
        memset(&row, 0, sizeof row);
        memcpy(row.name, sites[index].name, sites[index].name_bytes);
        row.name_bytes = sites[index].name_bytes;
        memcpy(tail + (uint32_t)index * SOURCES_SUBMIT_SITE_BYTES, &row, sizeof row);
    }
    ev_commit(run->out);
    return true;
}

static uint8_t sources_setup_copy_workers(const submit_ask_book *book, const uint8_t hash[SOURCES_HASH_BYTES],
                                          bool *add, uint8_t out_workers[SOURCES_SUBMIT_WORKERS_BYTES]) {
    uint8_t count = 0;
    for (uint32_t index = 0; index < submit_ask_worker_count(book); index++) {
        const uint8_t *existing = book->workers[index];
        bool same = memcmp(existing, hash, SOURCES_HASH_BYTES) == 0;
        if (same && !(*add)) continue;
        if (same && *add) *add = false;
        memcpy(out_workers + (uint32_t)count * SOURCES_HASH_BYTES, existing, SOURCES_HASH_BYTES);
        count += 1U;
    }
    return count;
}

static bool sources_setup_emit_workers(sources_setup_run *run, sources_submit_settings *head, uint8_t count) {
    uint8_t site_count = core_at_most_u8(submit_ask_site_count(run->submit), SOURCES_SUBMIT_SITES_MAX);
    head->worker_count = count;
    head->site_count = site_count;
    return sources_setup_send_submit(run, head, run->submit->sites, site_count);
}

static bool sources_setup_update_worker(sources_setup_run *run, uint32_t person, bool add) {
    uint8_t hash[SOURCES_HASH_BYTES];
    sources_submit_settings head = {.rate_per_hour = submit_ask_rate_limit(run->submit),
                                    .max_text_bytes = submit_ask_max_text_bytes(run->submit)};
    uint8_t count;
    if (!submit_ask_worker_hash(person, hash)) return false;
    count = sources_setup_copy_workers(run->submit, hash, &add, head.workers);
    if (add && count >= SOURCES_SUBMIT_WORKERS_MAX) {
        sources_setup_reply(run, "Refused: submit worker list is full (max 4).\n", 1U, SOURCES_SETUP_AUDIT_REFUSED);
        return false;
    }
    if (add) {
        memcpy(head.workers + (uint32_t)count * SOURCES_HASH_BYTES, hash, SOURCES_HASH_BYTES);
        count += 1U;
    }
    return sources_setup_emit_workers(run, &head, count);
}

static uint8_t sources_setup_count_sites(const submit_ask_book *book, core_str_t site, bool add, bool *present) {
    uint8_t count = 0;
    *present = false;
    for (uint32_t index = 0; index < submit_ask_site_count(book); index++) {
        const submit_ask_site_slot *slot = &book->sites[index];
        bool same = slot->name_bytes == site.len && memcmp(slot->name, site.ptr, site.len) == 0;
        if (same) *present = true;
        if (same && !add) continue;
        count += 1U;
    }
    return count;
}

static void sources_setup_put_site_row(unsigned char *dest, const uint8_t *name, size_t len) {
    sources_submit_site row;
    memset(&row, 0, sizeof row);
    memcpy(row.name, name, len);
    row.name_bytes = core_at_most_u8(len, SOURCES_SUBMIT_SITE_NAME_MAX);
    memcpy(dest, &row, sizeof row);
}

static void sources_setup_write_sites(const submit_ask_book *book, core_str_t site, bool add, unsigned char *tail) {
    uint8_t written = 0;
    for (uint32_t index = 0; index < submit_ask_site_count(book); index++) {
        const submit_ask_site_slot *slot = &book->sites[index];
        bool same = slot->name_bytes == site.len && memcmp(slot->name, site.ptr, site.len) == 0;
        if (same && !add) continue;
        sources_setup_put_site_row(tail + (uint32_t)written * SOURCES_SUBMIT_SITE_BYTES, slot->name, slot->name_bytes);
        written += 1U;
    }
    if (add) {
        sources_setup_put_site_row(tail + (uint32_t)written * SOURCES_SUBMIT_SITE_BYTES,
                                   (const uint8_t *)site.ptr, site.len);
    }
}

static bool sources_setup_emit_sites(sources_setup_run *run, core_str_t site, bool add, uint8_t count) {
    sources_submit_settings head = {.rate_per_hour = submit_ask_rate_limit(run->submit),
                                    .max_text_bytes = submit_ask_max_text_bytes(run->submit)};
    uint8_t total = count;
    unsigned char *tail;
    if (add) total += 1U;
    head.site_count = total;
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        memcpy(head.workers + index * SOURCES_HASH_BYTES, run->submit->workers[index], SOURCES_HASH_BYTES);
    }
    head.worker_count = core_at_most_u8(submit_ask_worker_count(run->submit), SOURCES_SUBMIT_WORKERS_MAX);
    tail = sources_setup_emit_submit_settings(run->out, &head, (uint32_t)total * SOURCES_SUBMIT_SITE_BYTES);
    if (tail == NULL) return false;
    sources_setup_write_sites(run->submit, site, add, tail);
    ev_commit(run->out);
    return true;
}

static bool sources_setup_update_site(sources_setup_run *run, core_str_t site, bool add) {
    bool present = false;
    uint8_t count;
    if (!sources_setup_site_valid((const uint8_t *)site.ptr, site.len)) {
        sources_setup_reply(run, "Refused: site must be 1 to 32 bytes of [a-z0-9_-].\n",
                            1U, SOURCES_SETUP_AUDIT_INVALID);
        return false;
    }
    count = sources_setup_count_sites(run->submit, site, add, &present);
    if (add && present) add = false;
    if (add && count >= SOURCES_SUBMIT_SITES_MAX) {
        sources_setup_reply(run, "Refused: submit site list is full (max 16).\n", 1U, SOURCES_SETUP_AUDIT_REFUSED);
        return false;
    }
    return sources_setup_emit_sites(run, site, add, count);
}

static void sources_setup_apply_worker(sources_setup_run *run, uint64_t person_raw, bool add) {
    uint32_t person = 0;
    if (person_raw < 1U || !sources_setup_narrow_u32(person_raw, &person)) {
        sources_setup_reply(run, "Refused: person must be at least 1.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    if (!sources_setup_update_worker(run, person, add)) return;
    run->viewed->items = 1U;
    sources_setup_reply(run, add ? "Added submit worker.\n" : "Removed submit worker.\n",
                        0U, SOURCES_SETUP_AUDIT_ALLOWED);
}

static void sources_setup_apply_site(sources_setup_run *run, core_str_t site, bool add) {
    if (!sources_setup_update_site(run, site, add)) return;
    run->viewed->items = 1U;
    sources_setup_reply(run, add ? "Added submit site.\n" : "Removed submit site.\n",
                        0U, SOURCES_SETUP_AUDIT_ALLOWED);
}

static void sources_setup_caller_submit(sources_setup_run *run, bool add) {
    uint64_t person_raw = 0;
    bool person_given = false;
    args_field site_field = {.name = "site", .missing = NULL, .wrong = "bad"};
    core_str_t site = {NULL, 0};
    args_rc site_res;
    if (!sources_setup_read_u64_opt(run, "person", &person_raw, &person_given)) {
        sources_setup_reply(run, "Refused: invalid person.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    site_res = args_string(run->reader, &site_field, &site);
    if (person_given && site_res == ARGS_ABSENT) sources_setup_apply_worker(run, person_raw, add);
    else if (!person_given && site_res == ARGS_GIVEN) sources_setup_apply_site(run, site, add);
    else sources_setup_reply(run, "Refused: pass either person or site for submit.\n",
                             1U, SOURCES_SETUP_AUDIT_INVALID);
}

static uint8_t sources_setup_count_hooks(const hooks_in_book *book, const sources_setup_hook_req *req) {
    uint8_t count = 0;
    for (uint32_t index = 0; index < hooks_in_account_count(book); index++) {
        const hooks_in_account_slot *slot = &book->accounts[index];
        if (slot->product == req->product && memcmp(slot->account_hash, req->hash, SOURCES_HASH_BYTES) == 0) continue;
        count += 1U;
    }
    return count;
}

static void sources_setup_write_hooks(const hooks_in_book *book, const sources_setup_hook_req *req,
                                      unsigned char *tail) {
    uint8_t written = 0;
    for (uint32_t index = 0; index < hooks_in_account_count(book); index++) {
        const hooks_in_account_slot *slot = &book->accounts[index];
        sources_hook_account row;
        if (slot->product == req->product && memcmp(slot->account_hash, req->hash, SOURCES_HASH_BYTES) == 0) continue;
        memset(&row, 0, sizeof row);
        memcpy(row.account_hash, slot->account_hash, SOURCES_HASH_BYTES);
        row.product = slot->product;
        memcpy(tail + (uint32_t)written * SOURCES_HOOK_ACCOUNT_BYTES, &row, sizeof row);
        written += 1U;
    }
    if (req->add) {
        sources_hook_account row;
        memset(&row, 0, sizeof row);
        memcpy(row.account_hash, req->hash, SOURCES_HASH_BYTES);
        row.product = req->product;
        memcpy(tail + (uint32_t)written * SOURCES_HOOK_ACCOUNT_BYTES, &row, sizeof row);
    }
}

static bool sources_setup_update_hook_acct(sources_setup_run *run, const sources_setup_hook_req *req) {
    sources_hook_settings head = {.dm_window_s = hooks_in_dm_window_s(run->hooks),
                                  .comment_window_s = hooks_in_comment_window_s(run->hooks)};
    uint8_t count = sources_setup_count_hooks(run->hooks, req);
    uint8_t total = count;
    unsigned char *tail;
    if (req->add && count >= SOURCES_HOOK_ACCOUNTS_MAX) {
        sources_setup_reply(run, "Refused: webhook account list is full (max 8).\n", 1U, SOURCES_SETUP_AUDIT_REFUSED);
        return false;
    }
    if (req->add) total += 1U;
    head.account_count = total;
    tail = sources_setup_emit_hook_settings(run->out, &head, (uint32_t)total * SOURCES_HOOK_ACCOUNT_BYTES);
    if (tail == NULL) return false;
    sources_setup_write_hooks(run->hooks, req, tail);
    ev_commit(run->out);
    return true;
}

static void sources_setup_caller_hooks(sources_setup_run *run, bool add) {
    uint64_t prod_raw = 0;
    bool prod_given = false;
    sources_setup_hook_req req = {.add = add};
    if (!sources_setup_read_u64_opt(run, "product", &prod_raw, &prod_given) || !prod_given ||
        (prod_raw != SOURCES_HOOK_PRODUCT_PAGE && prod_raw != SOURCES_HOOK_PRODUCT_INSTAGRAM) || !sources_setup_narrow_u8(prod_raw, &req.product)) {
        sources_setup_reply(run, "Refused: product must be 1 or 2.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    if (!sources_setup_read_hex_req(run, "account_hash", req.hash, SOURCES_HASH_BYTES)) {
        sources_setup_reply(run, "Refused: account_hash must be 64 lowercase hex digits.\n",
                            1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    if (!sources_setup_update_hook_acct(run, &req)) return;
    run->viewed->items = 1U;
    sources_setup_reply(run, add ? "Added webhook account.\n" : "Removed webhook account.\n",
                        0U, SOURCES_SETUP_AUDIT_ALLOWED);
}

static void sources_setup_caller_telegram(sources_setup_run *run, bool add) {
    sources_chat_change event = {.channel = SOURCES_CHANNEL_TELEGRAM};
    if (!sources_setup_read_hex_req(run, "chat_hash", event.chat_hash, SOURCES_HASH_BYTES)) {
        sources_setup_reply(run, "Refused: chat_hash must be 64 lowercase hex digits.\n",
                            1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    if (add && !telegram_in_chat_allowed(run->telegram, event.chat_hash) &&
        telegram_in_allow_count(run->telegram) >= SOURCES_ALLOW_CAP) {
        sources_setup_reply(run, "Refused: telegram chat list is full (max 64).\n", 1U, SOURCES_SETUP_AUDIT_REFUSED);
        return;
    }
    if (!(add ? sources_setup_emit_chat_added(run->out, &event) : sources_setup_emit_chat_removed(run->out, &event))) {
        sources_setup_reply(run, "Error: failed to emit chat change.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    run->viewed->items = 1U;
    sources_setup_reply(run, add ? "Added telegram chat.\n" : "Removed telegram chat.\n",
                        0U, SOURCES_SETUP_AUDIT_ALLOWED);
}

void sources_setup_handle_caller(sources_setup_run *run, bool add) {
    uint8_t source_id = 0;
    if (!sources_setup_keys_ok(run, sources_setup_caller_keys, sizeof sources_setup_caller_keys / sizeof sources_setup_caller_keys[0])) return;
    if (!sources_setup_read_source(run, &source_id)) {
        sources_setup_reply(run, "Refused: invalid source name.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
        return;
    }
    run->viewed->subject[0] = sources_setup_channel_of(source_id);
    if (source_id == SOURCES_SETUP_SRC_SUBMIT) sources_setup_caller_submit(run, add);
    else if (source_id == SOURCES_SETUP_SRC_HOOKS) sources_setup_caller_hooks(run, add);
    else if (source_id == SOURCES_SETUP_SRC_TELEGRAM) sources_setup_caller_telegram(run, add);
    else sources_setup_reply(run, "Refused: source has no caller list.\n", 1U, SOURCES_SETUP_AUDIT_INVALID);
}
