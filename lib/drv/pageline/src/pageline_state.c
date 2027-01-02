#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/pageline/src/pageline_internal.h"

enum { PAGELINE_PROTOCOL_VERSION = 1, PAGELINE_MARK_ROOM = PAGELINE_MARK_BYTES + 1, PAGELINE_ME_ROOM = PAGELINE_ME_BYTES + 1 };

pageline_person pageline_ask_person(const pageline_asks *asks, core_str_t email) {
    return asks->ops->person(asks->context, email);
}

static uint64_t pageline_ask_mark(const pageline_asks *asks) {
    return asks->ops->mark(asks->context);
}

static pageline_state pageline_ask_state(const pageline_asks *asks, const pageline_record *record, const pageline_page *page) {
    return asks->ops->state(asks->context, record->person, (core_str_t){page->address, page->address_len}, page->since_mark);
}

static void pageline_put_mark(json_writer_t *writer, uint64_t mark) {
    char digits[PAGELINE_MARK_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, digits, sizeof digits)) return;
    core_buf_put_u64(&text, mark);
    json_w_string(writer, core_buf_str(&text));
}

static void pageline_put_me(pageline *driver, pageline_person person) {
    const pageline_asks *asks = &driver->config.asks;
    char room[PAGELINE_ME_ROOM];
    core_buf_t signs;
    if (asks->ops->signs == NULL || !core_buf_init(&signs, room, sizeof room)) return;
    if (!asks->ops->signs(asks->context, person, &signs) || core_buf_overflow(&signs) || core_buf_len(&signs) == 0) return;
    json_w_key(&driver->writer, core_str_from_cstr("me"));
    json_w_string(&driver->writer, core_buf_str(&signs));
}

bool pageline_rights_ok(pageline *driver, uint32_t index, int64_t now_utc, bool wall_known) {
    const pageline_record *record = &driver->slots[index].record;
    core_str_t email = {record->email, record->email_len};
    pageline_person fresh;
    if (!wall_known || now_utc >= record->sign_in_end_utc) return false;
    fresh = pageline_ask_person(&driver->config.asks, email);
    return fresh.standing == PAGELINE_KNOWN && fresh.number == record->person.number;
}

static bool pageline_start_json(pageline *driver, uint32_t index, core_buf_t *text) {
    pageline_record *record = &driver->slots[index].record;
    if (!core_buf_init(text, driver->out_json, sizeof driver->out_json)) return false;
    record->last_number++;
    json_w_start(&driver->writer, text);
    json_w_begin_object(&driver->writer);
    json_w_key(&driver->writer, core_str_from_cstr("n"));
    json_w_u64(&driver->writer, record->last_number);
    return true;
}

static void pageline_send_json(pageline *driver, uint32_t index, const core_buf_t *text) {
    if (!json_w_done(&driver->writer) || !pageline_queue_text(driver, index, driver->out_json, core_buf_len(text))) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_INTERNAL);
        return;
    }
    pageline_pump_send(driver, index);
}

static void pageline_send_hello(pageline *driver, uint32_t index, uint64_t mark) {
    core_buf_t text;
    if (!pageline_start_json(driver, index, &text)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_INTERNAL);
        return;
    }
    json_w_key(&driver->writer, core_str_from_cstr("hello"));
    json_w_begin_object(&driver->writer);
    json_w_key(&driver->writer, core_str_from_cstr("v"));
    json_w_u64(&driver->writer, PAGELINE_PROTOCOL_VERSION);
    json_w_key(&driver->writer, core_str_from_cstr("mark"));
    pageline_put_mark(&driver->writer, mark);
    json_w_key(&driver->writer, core_str_from_cstr("every"));
    json_w_u64(&driver->writer, PAGELINE_ALIVE_S);
    pageline_put_me(driver, driver->slots[index].record.person);
    json_w_end_object(&driver->writer);
    json_w_end_object(&driver->writer);
    pageline_send_json(driver, index, &text);
}

static void pageline_put_checked(pageline *driver, pageline_record *record) {
    record->owed_checked = false;
    json_w_key(&driver->writer, core_str_from_cstr("checked"));
    json_w_bool(&driver->writer, true);
    json_w_key(&driver->writer, core_str_from_cstr("list"));
    json_w_u64(&driver->writer, record->list_number);
}

static void pageline_send_alive(pageline *driver, uint32_t index, bool checked) {
    pageline_record *record = &driver->slots[index].record;
    core_buf_t text;
    uint64_t mark = pageline_ask_mark(&driver->config.asks);
    if (!pageline_start_json(driver, index, &text)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_INTERNAL);
        return;
    }
    record->owed_alive = false;
    json_w_key(&driver->writer, core_str_from_cstr("alive"));
    json_w_bool(&driver->writer, true);
    if (checked) pageline_put_checked(driver, record);
    json_w_key(&driver->writer, core_str_from_cstr("mark"));
    pageline_put_mark(&driver->writer, mark);
    json_w_end_object(&driver->writer);
    pageline_send_json(driver, index, &text);
}

static void pageline_replace_held(pageline *driver, uint32_t index, const pageline_message *message) {
    pageline_record *record = &driver->slots[index].record;
    const uint16_t count = message->page_count;
    pageline_wipe(record->pages, sizeof record->pages);
    for (uint16_t item = 0; item < count; item++) record->pages[item] = driver->temp_pages[item];
    record->page_count = count;
    record->owed_changed = 0;
    record->owed_gone = 0;
    record->check_bits = core_at_most_u16(pageline_all_pages_mask(count), UINT16_MAX);
    record->list_bits = record->check_bits;
    record->list_number = message->list_number;
    record->owed_checked = message->list_number != 0;
    record->next_page = 0;
}

static void pageline_handle_greeting(pageline *driver, uint32_t index, const pageline_message *message) {
    pageline_slot *slot = &driver->slots[index];
    int64_t now_utc = 0;
    bool wall_known = pageline_wall(driver, &now_utc);
    bool valid_hello = message->has_version && message->version == PAGELINE_PROTOCOL_VERSION && (message->parts & PAGELINE_MSG_HELLO) != 0;
    bool extra_parts = (message->parts & (PAGELINE_MSG_HELD | PAGELINE_MSG_ALIVE | PAGELINE_MSG_ASK)) != 0;
    if (!valid_hello || !message->has_hello_mark || extra_parts) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_BAD_DATA);
        return;
    }
    if (!pageline_rights_ok(driver, index, now_utc, wall_known)) {
        pageline_queue_over(driver, index);
        return;
    }
    slot->record.greeted = true;
    slot->phase = PAGELINE_OPEN;
    slot->rights_due_ms = pageline_later(pageline_now(driver), PAGELINE_RIGHTS_MS);
    if (message->has_hello_held) pageline_replace_held(driver, index, message);
    pageline_send_hello(driver, index, pageline_ask_mark(&driver->config.asks));
}

void pageline_handle_message(pageline *driver, uint32_t index, const pageline_message *message) {
    pageline_slot *slot = &driver->slots[index];
    if (!slot->record.greeted) {
        pageline_handle_greeting(driver, index, message);
        return;
    }
    const bool named = (message->parts & PAGELINE_MSG_HELD) != 0;
    if (named) pageline_replace_held(driver, index, message);
    if ((message->parts & PAGELINE_MSG_ASK) != 0 && message->ask_value && !(named && slot->record.owed_checked)) slot->record.owed_alive = true;
}

typedef struct pageline_bits {
    uint16_t changed;
    uint16_t check;
    uint16_t list;
} pageline_bits;

static void pageline_remap_kept_bits(const pageline_record *record, uint16_t from_bit, uint16_t to_bit, pageline_bits *kept) {
    if ((record->owed_changed & from_bit) != 0) kept->changed |= to_bit;
    if ((record->check_bits & from_bit) != 0) kept->check |= to_bit;
    if ((record->list_bits & from_bit) != 0) kept->list |= to_bit;
}

static void pageline_compact_gone(pageline_record *record, uint16_t removed_mask) {
    uint16_t kept = 0;
    pageline_bits bits = {0};
    for (uint16_t item = 0; item < record->page_count; item++) {
        uint16_t bit = core_at_most_u16(1u << item, UINT16_MAX);
        if ((removed_mask & bit) != 0) continue;
        if (kept != item) record->pages[kept] = record->pages[item];
        pageline_remap_kept_bits(record, bit, core_at_most_u16(1u << kept, UINT16_MAX), &bits);
        kept++;
    }
    if (kept < PAGELINE_PAGES_MAX) pageline_wipe(record->pages + kept, (PAGELINE_PAGES_MAX - kept) * sizeof record->pages[0]);
    record->page_count = kept;
    record->owed_changed = bits.changed;
    record->owed_gone = 0;
    record->check_bits = bits.check;
    record->list_bits = bits.list;
    record->next_page = 0;
}

static void pageline_send_gone(pageline *driver, uint32_t index) {
    pageline_record *record = &driver->slots[index].record;
    uint16_t removed = record->owed_gone;
    core_buf_t text;
    if (!pageline_start_json(driver, index, &text)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_INTERNAL);
        return;
    }
    json_w_key(&driver->writer, core_str_from_cstr("gone"));
    json_w_begin_array(&driver->writer);
    for (uint16_t item = 0; item < record->page_count; item++) {
        if ((removed & (1u << item)) == 0) continue;
        json_w_string(&driver->writer, (core_str_t){record->pages[item].address, record->pages[item].address_len});
    }
    json_w_end_array(&driver->writer);
    json_w_end_object(&driver->writer);
    pageline_compact_gone(record, removed);
    pageline_send_json(driver, index, &text);
}

static uint16_t pageline_recheck_changed(pageline *driver, pageline_record *record) {
    uint16_t ready = 0;
    for (uint16_t item = 0; item < record->page_count; item++) {
        uint16_t bit = core_at_most_u16(1u << item, UINT16_MAX);
        pageline_state state;
        if ((record->owed_changed & bit) == 0) continue;
        state = pageline_ask_state(&driver->config.asks, record, &record->pages[item]);
        if (state == PAGELINE_PAGE_GONE) {
            record->owed_gone = core_at_most_u16(record->owed_gone | bit, UINT16_MAX);
        } else if (state == PAGELINE_PAGE_CHANGED) {
            ready = core_at_most_u16(ready | bit, UINT16_MAX);
        }
    }
    record->owed_changed = 0;
    return ready;
}

static void pageline_send_changed(pageline *driver, uint32_t index, uint16_t ready, uint64_t mark) {
    pageline_record *record = &driver->slots[index].record;
    core_buf_t text;
    if (!pageline_start_json(driver, index, &text)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_INTERNAL);
        return;
    }
    json_w_key(&driver->writer, core_str_from_cstr("changed"));
    json_w_begin_array(&driver->writer);
    for (uint16_t item = 0; item < record->page_count; item++) {
        if ((ready & (1u << item)) == 0) continue;
        json_w_string(&driver->writer, (core_str_t){record->pages[item].address, record->pages[item].address_len});
        record->pages[item].since_mark = mark;
    }
    json_w_end_array(&driver->writer);
    json_w_key(&driver->writer, core_str_from_cstr("mark"));
    pageline_put_mark(&driver->writer, mark);
    json_w_end_object(&driver->writer);
    pageline_send_json(driver, index, &text);
}

static void pageline_flush_pages(pageline *driver, uint32_t index, int64_t now_utc, bool wall_known) {
    pageline_record *record = &driver->slots[index].record;
    uint16_t ready;
    if (!pageline_rights_ok(driver, index, now_utc, wall_known)) {
        pageline_queue_over(driver, index);
        return;
    }
    if (record->owed_gone != 0) {
        pageline_send_gone(driver, index);
        return;
    }
    ready = pageline_recheck_changed(driver, record);
    if (record->owed_gone != 0) {
        record->owed_changed = ready;
        pageline_send_gone(driver, index);
    } else if (ready != 0) {
        pageline_send_changed(driver, index, ready, pageline_ask_mark(&driver->config.asks));
    }
}

static bool pageline_owes_pages(const pageline_record *record) {
    return record->owed_gone != 0 || record->owed_changed != 0;
}

static bool pageline_can_flush(const pageline_slot *slot) {
    return slot->phase == PAGELINE_OPEN && slot->record.greeted && !slot->record.over_queued && !pageline_send_pending(slot);
}

static void pageline_flush_list(pageline *driver, uint32_t index, int64_t now_utc, bool wall_known) {
    pageline_slot *slot = &driver->slots[index];
    while (pageline_can_flush(slot) && pageline_owes_pages(&slot->record)) pageline_flush_pages(driver, index, now_utc, wall_known);
    if (pageline_can_flush(slot)) pageline_send_alive(driver, index, true);
}

void pageline_flush_owed(pageline *driver, uint32_t index, int64_t now_utc, bool wall_known) {
    pageline_slot *slot = &driver->slots[index];
    uint64_t now_ms;
    if (!pageline_can_flush(slot)) return;
    if (slot->record.owed_checked && slot->record.list_bits == 0) {
        pageline_flush_list(driver, index, now_utc, wall_known);
        return;
    }
    if (slot->record.check_bits == 0 && pageline_owes_pages(&slot->record)) {
        pageline_flush_pages(driver, index, now_utc, wall_known);
        return;
    }
    now_ms = pageline_now(driver);
    if (slot->record.owed_alive || now_ms >= pageline_later(slot->last_sent_ms, PAGELINE_ALIVE_MS)) pageline_send_alive(driver, index, false);
}

bool pageline_scan_pending(const pageline *driver) {
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        const pageline_slot *slot = &driver->slots[index];
        if (slot->phase == PAGELINE_OPEN && slot->record.greeted && slot->record.check_bits != 0) return true;
    }
    return false;
}

static void pageline_mark_all_check(pageline *driver) {
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        pageline_record *record = &driver->slots[index].record;
        if (driver->slots[index].phase != PAGELINE_OPEN || !record->greeted || record->over_queued) continue;
        record->check_bits = core_at_most_u16(pageline_all_pages_mask(record->page_count), UINT16_MAX);
    }
}

static void pageline_apply_page_state(pageline_record *record, uint16_t bit, pageline_state state, uint64_t current_mark) {
    uint16_t clear_bit = core_at_most_u16(UINT16_MAX ^ bit, UINT16_MAX);
    if (state == PAGELINE_PAGE_GONE) {
        record->owed_gone |= bit;
        record->owed_changed &= clear_bit;
    } else if (state == PAGELINE_PAGE_CHANGED && (record->owed_gone & bit) == 0) {
        record->owed_changed |= bit;
        record->changed_mark = current_mark;
    } else if (state == PAGELINE_PAGE_SAME) {
        record->owed_changed &= clear_bit;
    }
}

static bool pageline_poll_one_page(pageline *driver, uint32_t index, uint64_t current_mark) {
    pageline_record *record = &driver->slots[index].record;
    for (uint32_t step = 0; step < record->page_count; step++) {
        uint32_t page_index = (record->next_page + step) % record->page_count;
        uint16_t bit = core_at_most_u16(1u << page_index, UINT16_MAX);
        pageline_state state;
        if ((record->check_bits & bit) == 0) continue;
        record->next_page = core_at_most_u8((page_index + 1u) % record->page_count, PAGELINE_PAGES_MAX);
        record->check_bits &= core_at_most_u16(UINT16_MAX ^ bit, UINT16_MAX);
        record->list_bits &= core_at_most_u16(UINT16_MAX ^ bit, UINT16_MAX);
        state = pageline_ask_state(&driver->config.asks, record, &record->pages[page_index]);
        pageline_apply_page_state(record, bit, state, current_mark);
        return true;
    }
    return false;
}

static void pageline_check_mark_move(pageline *driver, uint64_t now_ms, uint64_t *current_mark) {
    if (now_ms < driver->next_poll_ms) {
        *current_mark = driver->last_mark;
        return;
    }
    *current_mark = pageline_ask_mark(&driver->config.asks);
    driver->next_poll_ms = pageline_later(now_ms, PAGELINE_POLL_MS);
    if (!driver->mark_seen || *current_mark != driver->last_mark) {
        driver->mark_seen = true;
        driver->last_mark = *current_mark;
        pageline_mark_all_check(driver);
    }
}

void pageline_poll_states(pageline *driver, uint64_t now_ms) {
    uint64_t current_mark = 0;
    uint32_t asked = 0;
    uint32_t idle_steps = 0;
    pageline_check_mark_move(driver, now_ms, &current_mark);
    while (asked < PAGELINE_TURN_ASKS && idle_steps < PAGELINE_LINES) {
        uint32_t index = driver->scan_next;
        const pageline_slot *slot = &driver->slots[index];
        driver->scan_next = (driver->scan_next + 1u) % PAGELINE_LINES;
        if (slot->phase == PAGELINE_OPEN && slot->record.greeted && !slot->record.over_queued &&
            slot->record.check_bits != 0 && pageline_poll_one_page(driver, index, current_mark)) {
            asked++;
            idle_steps = 0;
        } else {
            idle_steps++;
        }
    }
}
