#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/telegram/telegram_parse.h"

void telegram_gos_on_started(void *state, const ev_head *head, const ev_started *event) {
    telegram_go_table *table = state;
    (void)head;
    (void)event;
    if (table == NULL) return;
    memset(table, 0, sizeof *table);
}

void telegram_gos_on_go(void *state, const ev_head *head, const outcall_go *event) {
    telegram_go_table *table = state;
    channels_call_arg arg;
    telegram_go_slot *slot;
    uint32_t index;
    uint8_t copy_len;
    if (table == NULL || head == NULL || event == NULL || event->service != TELEGRAM_SERVICE) return;
    memcpy(&arg, event->arg, sizeof arg);
    index = table->next_slot % TELEGRAM_GO_SLOTS;
    slot = &table->slots[index];
    memset(slot, 0, sizeof *slot);
    slot->go_seq = head->seq;
    slot->call = event->call;
    slot->operation = event->operation;
    slot->used = 1u;
    copy_len = arg.ref_bytes <= CHANNELS_CALL_REF_MAX ? arg.ref_bytes : CHANNELS_CALL_REF_MAX;
    slot->ref_bytes = copy_len;
    if (copy_len > 0) memcpy(slot->ref, arg.ref, copy_len);
    table->next_slot = (index + 1u) % TELEGRAM_GO_SLOTS;
}

static void mark_answered(telegram_go_table *table, uint64_t go_seq) {
    if (table == NULL) return;
    for (uint32_t index = 0; index < TELEGRAM_GO_SLOTS; index++) {
        if (table->slots[index].used != 0 && table->slots[index].go_seq == go_seq) {
            table->slots[index].answered = 1u;
            return;
        }
    }
}

void telegram_gos_on_answered(void *state, const ev_head *head, const outcall_answered *event) {
    (void)head;
    if (event == NULL) return;
    mark_answered(state, event->go_seq);
}

void telegram_gos_on_result(void *state, const ev_head *head, const outcall_result *event) {
    (void)head;
    if (event == NULL) return;
    mark_answered(state, event->go_seq);
}

void telegram_gos_on_done(void *state, const ev_head *head, const outcall_done *event) {
    telegram_go_table *table = state;
    (void)head;
    if (table == NULL || event == NULL || event->service != TELEGRAM_SERVICE) return;
    for (uint32_t index = 0; index < TELEGRAM_GO_SLOTS; index++) {
        if (table->slots[index].used != 0 && table->slots[index].call == event->call &&
            table->slots[index].operation == event->operation) {
            memset(&table->slots[index], 0, sizeof table->slots[index]);
            return;
        }
    }
}
