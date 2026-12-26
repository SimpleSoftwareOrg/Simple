#include "systems/factory_faults/fault/catalog/fault_sound.h"

#include <stddef.h>
#include <string.h>

#include "systems/factory_faults/fault/catalog/src/fault_rules.h"

typedef bool (*fault_rule_fn)(const unsigned char *payload, core_str_t tail);

typedef struct fault_rule {
    const ev_entry *entry;
    fault_rule_fn holds;
} fault_rule;

static bool when_known(uint8_t when) {
    return when >= FAULT_WHEN_OPENED && when <= FAULT_WHEN_TO_LANDING;
}

static bool opened_holds(const unsigned char *payload, core_str_t tail) {
    fault_opened opened;
    memcpy(&opened, payload, sizeof opened);
    return tail.len == 0 && fault_key_whole(&opened.item) && fault_key_whole(&opened.back) && when_known(opened.when);
}

static bool refused_holds(const unsigned char *payload, core_str_t tail) {
    fault_refused refused;
    memcpy(&refused, payload, sizeof refused);
    return tail.len == 0 && fault_key_whole(&refused.item) && when_known(refused.when);
}

static bool excused_holds(const unsigned char *payload, core_str_t tail) {
    fault_excused excused;
    memcpy(&excused, payload, sizeof excused);
    return tail.len == 0 && fault_key_whole(&excused.ask) && fault_end_fits(excused.asks, excused.until_us);
}

static bool work_closed_holds(const unsigned char *payload, core_str_t tail) {
    fault_work_closed closed;
    memcpy(&closed, payload, sizeof closed);
    bool known = closed.item_how >= FAULT_ITEM_APPROVED && closed.item_how <= FAULT_ITEM_ALREADY_DONE;
    if (tail.len != 0 || !fault_key_whole(&closed.item) || !fault_key_whole(&closed.other)) return false;
    if ((closed.cause != 0) != (closed.cause_kind != FAULT_CAUSE_NONE)) return false;
    return known && (closed.item_how != FAULT_ITEM_DOUBLE || closed.other.seq != 0);
}

static bool still_waits(uint8_t became) {
    return became == FAULT_CODE_COUNTED_ADDED || became == FAULT_CODE_COUNTED_WAITS || became == FAULT_CODE_COUNTED_WAITS_FOR_YES;
}

static bool wish_lost_holds(const unsigned char *payload, core_str_t tail) {
    fault_wish_lost lost;
    memcpy(&lost, payload, sizeof lost);
    bool ours = lost.cause_kind == FAULT_CAUSE_GUARD || lost.cause_kind == FAULT_CAUSE_SWEEP || lost.cause_kind == FAULT_CAUSE_KIND;
    if (tail.len != 0 || !ours || lost.cause == 0) return false;
    if (lost.lost_by == FAULT_LOST_ITEM_COUNTED) return !still_waits(lost.code);
    return lost.lost_by == FAULT_LOST_ITEM_REFUSED && lost.code != FAULT_CODE_ITEM_IS_OPEN;
}

static bool excuse_lost_holds(const unsigned char *payload, core_str_t tail) {
    fault_excuse_lost lost;
    memcpy(&lost, payload, sizeof lost);
    if (tail.len != 0 || (lost.asks != FAULT_ASKS_FOR_TIME && lost.asks != FAULT_ASKS_IT_WAS_NONE)) return false;
    if (lost.lost_by == FAULT_LOST_ASK_REFUSED) return lost.own != 0 && lost.until_us == 0 && lost.code != FAULT_CODE_ASK_IS_OPEN;
    bool settled = lost.lost_by == FAULT_LOST_SENT_BACK || lost.lost_by == FAULT_LOST_WITHDRAWN;
    return settled && lost.own == 0 && fault_end_fits(lost.asks, lost.until_us);
}

static bool work_undone_holds(const unsigned char *payload, core_str_t tail) {
    fault_work_undone undone;
    memcpy(&undone, payload, sizeof undone);
    return tail.len == 0 && fault_key_whole(&undone.item);
}

static bool guard_fits(const fault_closed *closed) {
    if (closed->how == FAULT_HOW_GUARDED) return fault_guard_named(closed->answer, closed->check);
    return closed->check == 0 && closed->answer <= FAULT_ANSWER_REHEARSAL;
}

static bool closed_holds(const unsigned char *payload, core_str_t tail) {
    fault_closed closed;
    memcpy(&closed, payload, sizeof closed);
    bool known = closed.how >= FAULT_HOW_GUARDED && closed.how <= FAULT_HOW_WAS_NONE;
    if (tail.len != 0 || !fault_key_whole(&closed.item) || !known) return false;
    if ((closed.until_us != 0) != (closed.how == FAULT_HOW_EXCUSED) || (closed.other != 0) != (closed.how == FAULT_HOW_DOUBLE)) return false;
    return guard_fits(&closed) && fault_sight_fits(closed.answer, closed.sees);
}

static bool opened_again_holds(const unsigned char *payload, core_str_t tail) {
    fault_opened_again again;
    memcpy(&again, payload, sizeof again);
    return tail.len == 0 && fault_key_whole(&again.item) && (again.until_us != 0) == (again.reopened_by == FAULT_AGAIN_EXCEPTION_OVER);
}

static bool guard_failed_holds(const unsigned char *payload, core_str_t tail) {
    fault_guard_failed failed;
    memcpy(&failed, payload, sizeof failed);
    if (tail.len != 0 || !fault_guard_named(failed.answer, failed.check) || !fault_sight_fits(failed.answer, failed.sees)) return false;
    return (failed.check_version != 0) == fault_answer_is_test(failed.answer);
}

static const fault_rule rules[] = {
    {&fault_opened_entry, opened_holds},
    {&fault_refused_entry, refused_holds},
    {&fault_kinded_entry, fault_kinded_holds},
    {&fault_answered_entry, fault_answered_holds},
    {&fault_proven_entry, fault_proven_holds},
    {&fault_excuse_wanted_entry, fault_excuse_wanted_holds},
    {&fault_excused_entry, excused_holds},
    {&fault_control_wanted_entry, fault_control_wanted_holds},
    {&fault_sweep_wanted_entry, fault_sweep_wanted_holds},
    {&fault_work_closed_entry, work_closed_holds},
    {&fault_wish_lost_entry, wish_lost_holds},
    {&fault_excuse_lost_entry, excuse_lost_holds},
    {&fault_work_undone_entry, work_undone_holds},
    {&fault_closed_entry, closed_holds},
    {&fault_opened_again_entry, opened_again_holds},
    {&fault_guard_failed_entry, guard_failed_holds},
};

bool fault_sound(const ev_entry *entry, const unsigned char *payload, uint32_t bytes) {
    for (size_t place = 0; place < sizeof rules / sizeof rules[0]; place++) {
        if (rules[place].entry != entry) continue;
        if (bytes < entry->fixed_bytes) return false;
        const core_str_t tail = {(const char *)payload + entry->fixed_bytes, bytes - entry->fixed_bytes};
        return rules[place].holds(payload, tail);
    }
    return false;
}
