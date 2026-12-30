#include <string.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/explorebook/src/explorebook_part.h"

static void apply_target_row(explorebook_target_row *tgt, const explore_target *event, ev_bytes tail) {
    tgt->project = event->project;
    tgt->kind = event->kind;
    tgt->name_bytes = event->name_bytes;
    memset(tgt->name, 0, sizeof tgt->name);
    memcpy(tgt->name, tail.bytes, event->name_bytes);
}

static bool target_event_fits(const explorebook_book *book, const explore_target *event) {
    return explorebook_target_slot(book, event->target) != EXPLOREBOOK_NO_INDEX &&
           explorebook_version_slot(book, event->version) != EXPLOREBOOK_NO_INDEX;
}

void explorebook_book_on_target(explorebook_book *book, const ev_head *head, const explore_target *event, ev_bytes tail) {
    (void)head;
    if (!explore_target_sound(event) || tail.len != event->name_bytes) return;
    if (!target_event_fits(book, event)) return;
    uint32_t tgt_idx = explorebook_alloc_target(book, event->target);
    uint32_t ver_idx = explorebook_alloc_version(book, event->version);
    if (tgt_idx == EXPLOREBOOK_NO_INDEX || ver_idx == EXPLOREBOOK_NO_INDEX) return;
    apply_target_row(&book->targets[tgt_idx], event, tail);
    explorebook_version_row *ver = &book->versions[ver_idx];
    ver->good_version = event->good_version;
    ver->app_first = event->app_first;
    ver->screens_first = event->screens_first;
    ver->target = event->target;
    ver->is_on = event->is_on != 0 ? 1 : 0;
    ver->live = event->live != 0 ? 1 : 0;
    ver->has_screen = event->screens_first != 0 ? 1 : 0;
    if (ver->live != 0) explorebook_mark_live_finds(book, ver_idx);
}

static bool fold_judged_row(explorebook_book *book, uint32_t tgt_idx, bool is_live, const explore_judged_row *row) {
    explorebook_rule_ref ref = {.rule_part = row->rule_part, .target = book->targets[tgt_idx].target,
                                .rule_number = row->rule_number, .rule_family = row->rule_family};
    uint32_t rule_idx = explorebook_alloc_rule(book, &ref);
    if (rule_idx == EXPLOREBOOK_NO_INDEX) return false;
    explorebook_set_coverage(book, tgt_idx, rule_idx, row->state);
    if (!is_live) return true;
    explorebook_rule_row *rule = &book->rules[rule_idx];
    if (row->state == EXPLORE_RULE_NOT_COUNTED || row->times == UINT32_MAX) {
        rule->not_counted = 1;
    } else if (row->state == EXPLORE_RULE_LOOKED) {
        rule->good_judged = explorebook_sat_add_u64(rule->good_judged, row->times);
    }
    return true;
}

static uint8_t version_refusal(const explorebook_book *book, uint64_t version, uint32_t target) {
    uint32_t ver_idx = explorebook_version_index(book, version);
    if (ver_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_VERSION_NOT_KNOWN;
    return book->versions[ver_idx].target == target ? 0 : EXPLORE_REFUSED_CONTRADICTS;
}

uint8_t explorebook_take_judged(explorebook_book *book, const ev_head *head, const explore_judged *event, ev_bytes tail) {
    (void)head;
    if (!explore_judged_sound(event, tail)) return EXPLORE_REFUSED_CONTRADICTS;
    uint8_t reason = version_refusal(book, event->version, event->target);
    if (reason != 0) return reason;
    bool is_live = book->versions[explorebook_version_index(book, event->version)].live != 0;
    uint32_t tgt_idx = explorebook_target_index(book, event->target);
    for (uint32_t place = 0; place < event->count; place++) {
        explore_judged_row row;
        memcpy(&row, tail.bytes + place * sizeof row, sizeof row);
        if (!fold_judged_row(book, tgt_idx, is_live, &row)) reason = EXPLORE_REFUSED_RULES_FULL;
    }
    return reason;
}

static void count_find(explorebook_cause_row *cause, bool begins_case) {
    if (begins_case && cause->last_case != 0) cause->case_base = cause->count;
    cause->count = explorebook_sat_add_u32(cause->count, 1);
}

static void record_found_on_cause(explorebook_cause_row *cause, const ev_head *head,
                                  const explorebook_found_pack *pack) {
    cause->last_seen_seq = head->seq;
    if (cause->has_wait != 0 || cause->has_checked != 0 || cause->has_open != 0) return;
    cause->target = pack->event->target;
    cause->rule_index = pack->rule_idx;
    cause->last_find_seq = head->seq;
    cause->last_find_version = pack->event->version;
    cause->last_find_us = ev_time_known(head) ? head->time_us : INT64_MIN;
    cause->find_steps = pack->event->steps;
    cause->find_way = pack->event->way;
    cause->find_rule_bytes = pack->event->rule_bytes;
    memset(cause->find_rule, 0, sizeof cause->find_rule);
    memcpy(cause->find_rule, pack->tail.bytes, pack->event->rule_bytes);
}

static void fill_wait_row(explorebook_wait_row *wait, const ev_head *head, const explorebook_found_pack *pack) {
    memset(wait, 0, sizeof *wait);
    wait->find = head->seq;
    wait->cause = pack->event->cause;
    wait->version = pack->event->version;
    wait->find_us = ev_time_known(head) ? head->time_us : INT64_MIN;
    wait->order_seq = head->seq;
    wait->target = pack->event->target;
    wait->steps = pack->event->steps;
    wait->cause_index = pack->cause_idx;
    wait->rule_index = pack->rule_idx;
    wait->rule_bytes = pack->event->rule_bytes;
    wait->way = pack->event->way;
    wait->used = 1;
    memcpy(wait->rule_text, pack->tail.bytes, pack->event->rule_bytes);
}

static void enqueue_wait(explorebook_book *book, const ev_head *head, const explorebook_found_pack *pack) {
    uint32_t wait_idx = explorebook_wait_slot(book, pack->event->target);
    explorebook_drop_wait(book, wait_idx);
    fill_wait_row(&book->waits[wait_idx], head, pack);
    book->causes[pack->cause_idx].has_wait = 1;
}

static uint8_t keep_find(explorebook_book *book, const ev_head *head, explorebook_found_pack *pack) {
    const explore_found *event = pack->event;
    const explorebook_version_row *ver = explorebook_find_version(book, event->version);
    bool lists = explorebook_listing_of(explorebook_find_cause(book, event->cause), ver) == EXPLOREBOOK_LIST_YES;
    if (lists && explorebook_wait_slot(book, event->target) == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_LIST_FULL;
    pack->cause_idx = explorebook_alloc_cause(book, event->cause, head->seq);
    if (pack->cause_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_CAUSES_FULL;
    count_find(&book->causes[pack->cause_idx], lists);
    record_found_on_cause(&book->causes[pack->cause_idx], head, pack);
    if (lists) enqueue_wait(book, head, pack);
    return 0;
}

uint8_t explorebook_take_found(explorebook_book *book, const ev_head *head, const explore_found *event, ev_bytes tail) {
    if (!explore_found_sound(event) || tail.len != event->rule_bytes) return EXPLORE_REFUSED_CONTRADICTS;
    uint8_t reason = version_refusal(book, event->version, event->target);
    if (reason != 0) return reason;
    explorebook_rule_ref ref = {.rule_part = event->rule_part, .target = event->target,
                                .rule_number = event->rule_number, .rule_family = event->rule_family};
    explorebook_found_pack pack = {.event = event, .tail = tail, .rule_idx = explorebook_alloc_rule(book, &ref)};
    if (pack.rule_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_RULES_FULL;
    explorebook_note_trial_find(book, pack.rule_idx, explorebook_version_index(book, event->version), head->seq);
    return keep_find(book, head, &pack);
}

static bool checked_keeps_waiting(const explorebook_book *book, const explorebook_wait_row *wait,
                                  const explore_checked *event, int64_t now_us) {
    uint32_t ver_idx = explorebook_version_index(book, wait->version);
    bool ver_on = ver_idx != EXPLOREBOOK_NO_INDEX && book->versions[ver_idx].is_on != 0;
    if (event->end != EXPLORE_END_ALL_RUNS) return ver_on && !explorebook_day_passed(now_us, wait->find_us);
    if (!ver_on || explorebook_target_is_on(book, wait->target)) return false;
    return event->finished == 0 && event->came_back < event->runs;
}

static bool checked_cause_blocked(const explorebook_cause_row *cause, const explorebook_version_row *ver,
                                  bool different_cause) {
    if (cause->has_open != 0) return true;
    if (cause->has_closed != 0 && !explorebook_version_newer_than_close(cause, ver->app_first, ver->screens_first)) {
        return true;
    }
    return different_cause && cause->has_checked != 0;
}

static uint8_t save_checked_proof(explorebook_book *book, const ev_head *head, const explorebook_wait_row *wait,
                                  const explore_checked *event) {
    const explorebook_version_row *ver = explorebook_find_version(book, wait->version);
    if (event->end != EXPLORE_END_ALL_RUNS || ver == NULL || ver->is_on == 0) return 0;
    uint32_t cause_idx = explorebook_alloc_cause(book, event->cause, head->seq);
    if (cause_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_CAUSES_FULL;
    explorebook_cause_row *cause = &book->causes[cause_idx];
    bool different_cause = event->cause != wait->cause;
    if (checked_cause_blocked(cause, ver, different_cause)) return 0;
    cause->last_seen_seq = head->seq;
    if (different_cause) {
        explorebook_drop_cause_wait(book, event->cause);
        explorebook_copy_find_to_cause(cause, wait);
        count_find(cause, true);
    }
    explorebook_store_checked(cause, head->seq, event);
    return 0;
}

uint8_t explorebook_take_checked(explorebook_book *book, const ev_head *head, const explore_checked *event) {
    if (!explore_checked_sound(event)) return EXPLORE_REFUSED_CONTRADICTS;
    uint32_t wait_idx = explorebook_wait_index_by_find(book, event->find);
    if (wait_idx == EXPLOREBOOK_NO_INDEX) return event->end == EXPLORE_END_ALL_RUNS ? EXPLORE_REFUSED_FIND_NOT_LISTED : 0;
    if (checked_keeps_waiting(book, &book->waits[wait_idx], event, head->time_us)) return 0;
    uint8_t reason = save_checked_proof(book, head, &book->waits[wait_idx], event);
    explorebook_drop_wait(book, wait_idx);
    return reason;
}

static void mark_cause_opened(explorebook_book *book, uint32_t cause_idx, uint64_t seq) {
    explorebook_cause_row *cause = &book->causes[cause_idx];
    cause->has_open = 1;
    cause->has_checked = 0;
    cause->has_closed = 0;
    cause->quiet = 0;
    cause->seen_tier = 0;
    cause->last_seen_seq = seq;
}

static void fill_case_row(explorebook_case_row *row, uint64_t seq, uint32_t cause_idx,
                          const explore_case_opened *event) {
    memset(row, 0, sizeof *row);
    row->case_number = seq;
    row->cause = event->cause;
    row->version = event->version;
    row->target = event->target;
    row->project = event->project;
    row->cause_index = cause_idx;
    row->about = event->about;
    row->used = 1;
}

void explorebook_book_on_case_opened(explorebook_book *book, const ev_head *head, const explore_case_opened *event) {
    uint32_t slot = explorebook_alloc_case(book);
    uint32_t cause_idx = explorebook_alloc_cause(book, event->cause, head->seq);
    if (slot == EXPLOREBOOK_NO_INDEX || cause_idx == EXPLOREBOOK_NO_INDEX) return;
    fill_case_row(&book->cases[slot], head->seq, cause_idx, event);
    book->cases[slot].rule_index = book->causes[cause_idx].rule_index;
    mark_cause_opened(book, cause_idx, head->seq);
    book->cases_since_limit = explorebook_sat_add_u32(book->cases_since_limit, 1);
    if (event->about != EXPLORE_ABOUT_SIMULATION) return;
    uint32_t tgt_idx = explorebook_alloc_target(book, event->target);
    if (tgt_idx == EXPLOREBOOK_NO_INDEX) return;
    book->targets[tgt_idx].sim_paused = 1;
    book->targets[tgt_idx].sim_case = head->seq;
}

void explorebook_book_on_case_seen(explorebook_book *book, const ev_head *head, const explore_case_seen *event) {
    (void)head;
    uint32_t cause_idx = explorebook_cause_index(book, event->cause);
    uint8_t tier = explorebook_seen_tier_of(event->times);
    if (cause_idx != EXPLOREBOOK_NO_INDEX && tier > book->causes[cause_idx].seen_tier) {
        book->causes[cause_idx].seen_tier = tier;
    }
}

static void record_cause_closed(explorebook_book *book, const ev_head *head, const explore_case_closed *event) {
    uint32_t cause_idx = explorebook_alloc_cause(book, event->cause, head->seq);
    if (cause_idx == EXPLOREBOOK_NO_INDEX) return;
    explorebook_cause_row *cause = &book->causes[cause_idx];
    uint32_t ver_idx = explorebook_version_index(book, event->version);
    bool no_ages = event->app_first == 0 && event->screens_first == 0 && ver_idx != EXPLOREBOOK_NO_INDEX;
    cause->has_open = 0;
    cause->has_checked = 0;
    cause->has_closed = 1;
    cause->last_case = event->case_number;
    cause->close_app_first = no_ages ? book->versions[ver_idx].app_first : event->app_first;
    cause->close_screens_first = no_ages ? book->versions[ver_idx].screens_first : event->screens_first;
    cause->quiet = event->quiet;
    cause->last_seen_seq = head->seq;
}

static bool is_quiet_close_how(uint8_t how) {
    return how == EXPLORE_HOW_NO_FAULT || how == EXPLORE_HOW_RULE_WRONG || how == EXPLORE_HOW_RIGHT;
}

static bool drop_told_wait(explorebook_book *book, const explore_case_closed *event) {
    if (!is_quiet_close_how(event->how) || explorebook_find_wait_by_cause(book, event->cause) == NULL) return false;
    explorebook_drop_cause_wait(book, event->cause);
    return true;
}

uint8_t explorebook_take_case_closed(explorebook_book *book, const ev_head *head, const explore_case_closed *event) {
    if (!explore_case_closed_sound(event)) return EXPLORE_REFUSED_CONTRADICTS;
    if (version_refusal(book, event->version, event->target) == EXPLORE_REFUSED_CONTRADICTS) return EXPLORE_REFUSED_CONTRADICTS;
    uint32_t case_idx = explorebook_case_index(book, event->case_number);
    uint32_t tgt_idx = explorebook_target_index(book, event->target);
    if (case_idx == EXPLOREBOOK_NO_INDEX) return drop_told_wait(book, event) ? 0 : EXPLORE_REFUSED_CASE_NOT_OPEN;
    const explorebook_case_row *open = &book->cases[case_idx];
    if (open->cause != event->cause || open->target != event->target) return EXPLORE_REFUSED_CONTRADICTS;
    memset(&book->cases[case_idx], 0, sizeof book->cases[case_idx]);
    record_cause_closed(book, head, event);
    if (tgt_idx != EXPLOREBOOK_NO_INDEX && book->targets[tgt_idx].sim_case == event->case_number) {
        book->targets[tgt_idx].sim_paused = 0;
        book->targets[tgt_idx].sim_case = 0;
    }
    return 0;
}

void explorebook_book_on_rule_changed(explorebook_book *book, const ev_head *head, const explore_rule_changed *event) {
    (void)head;
    explorebook_rule_ref ref = {.rule_part = event->rule_part, .target = event->target,
                                .rule_number = event->rule_number, .rule_family = event->rule_family};
    uint32_t rule_idx = explorebook_alloc_rule(book, &ref);
    if (rule_idx == EXPLOREBOOK_NO_INDEX) return;
    explorebook_rule_row *rule = &book->rules[rule_idx];
    rule->state = event->state;
    if (event->why == EXPLORE_CHANGE_PERSON && (event->state == EXPLORE_STATE_LIVE || event->state == EXPLORE_STATE_TRIAL)) {
        explorebook_clear_rule_quiet(book, rule_idx);
    }
    if (event->why == EXPLORE_CHANGE_PERSON && event->state == EXPLORE_STATE_TRIAL) explorebook_restart_trial(book, rule_idx);
}

static void fold_person_pause(explorebook_book *book, const explore_paused *event) {
    if (event->target == 0) {
        book->initialized = 1;
        book->all_off = event->is_on != 0 ? 1 : 0;
        return;
    }
    uint32_t tgt_idx = explorebook_alloc_target(book, event->target);
    if (tgt_idx != EXPLOREBOOK_NO_INDEX) book->targets[tgt_idx].person_paused = event->is_on != 0 ? 1 : 0;
}

static void fold_sim_pause(explorebook_book *book, const explore_paused *event) {
    uint32_t tgt_idx = explorebook_alloc_target(book, event->target);
    if (tgt_idx == EXPLOREBOOK_NO_INDEX) return;
    book->targets[tgt_idx].sim_paused = event->is_on != 0 ? 1 : 0;
    book->targets[tgt_idx].sim_case = event->is_on != 0 ? event->case_number : 0;
}

void explorebook_book_on_paused(explorebook_book *book, const ev_head *head, const explore_paused *event) {
    (void)head;
    if (event->why == EXPLORE_PAUSE_LIMIT) book->limit_paused = event->is_on != 0 ? 1 : 0;
    else if (event->why == EXPLORE_PAUSE_PERSON) fold_person_pause(book, event);
    else if (event->why == EXPLORE_PAUSE_SIMULATION && event->target != 0) fold_sim_pause(book, event);
}

uint8_t explorebook_limit_refusal(const explore_limit_set *event) {
    if (!explorebook_is_person(event->caller)) return EXPLORE_REFUSED_ONLY_A_PERSON;
    return event->limit == 0 ? EXPLORE_REFUSED_CONTRADICTS : 0;
}

void explorebook_book_on_limit_set(explorebook_book *book, const ev_head *head, const explore_limit_set *event) {
    (void)head;
    if (explorebook_limit_refusal(event) != 0) return;
    book->limit = event->limit;
    book->cases_since_limit = 0;
    book->limit_paused = 0;
}

uint8_t explorebook_take_found_again(explorebook_book *book, const ev_head *head, const explore_found_again *event) {
    if (!explore_found_again_sound(event)) return EXPLORE_REFUSED_CONTRADICTS;
    uint8_t reason = version_refusal(book, event->version, event->target);
    if (reason != 0) return reason;
    uint32_t ver_idx = explorebook_version_index(book, event->version);
    uint32_t cause_idx = explorebook_cause_index(book, event->cause);
    if (cause_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_NEEDS_FOLDER;
    explorebook_cause_row *cause = &book->causes[cause_idx];
    explorebook_note_trial_find(book, cause->rule_index, ver_idx, cause->last_find_seq);
    if (explorebook_listing_of(cause, &book->versions[ver_idx]) == EXPLOREBOOK_LIST_YES) return EXPLORE_REFUSED_NEEDS_FOLDER;
    cause->last_seen_seq = head->seq;
    cause->count = explorebook_sat_add_u32(cause->count, event->times);
    return 0;
}

uint8_t explorebook_take_rule_named(explorebook_book *book, const ev_head *head, const explore_rule_named *event) {
    if (!explore_rule_named_sound(event)) return EXPLORE_REFUSED_CONTRADICTS;
    const explorebook_version_row *ver = explorebook_find_version(book, event->version);
    if (ver == NULL) return EXPLORE_REFUSED_VERSION_NOT_KNOWN;
    if (event->target != 0 && event->target != ver->target) return EXPLORE_REFUSED_CONTRADICTS;
    explorebook_rule_ref ref = {.rule_part = event->rule_part, .target = event->target,
                                .rule_number = event->rule_number, .rule_family = event->rule_family};
    uint32_t rule_idx = explorebook_alloc_rule(book, &ref);
    if (rule_idx == EXPLOREBOOK_NO_INDEX) return EXPLORE_REFUSED_RULES_FULL;
    explorebook_rule_row *rule = &book->rules[rule_idx];
    if (!explorebook_named_is_newer(rule, ver, head->seq)) return 0;
    rule->named_seq = head->seq;
    rule->named_app_first = ver->app_first;
    rule->named_screens_first = ver->screens_first;
    rule->named_has_screen = ver->has_screen;
    rule->named_ended = event->ended != 0 ? 1 : 0;
    return 0;
}

void explorebook_book_on_refused(explorebook_book *book, const ev_head *head, const explore_refused *event) {
    (void)head;
    book->last_refused_reason = event->reason;
    book->refused_count = explorebook_sat_add_u32(book->refused_count, 1);
}

void explorebook_book_on_started(explorebook_book *book, const ev_head *head, const ev_started *event) {
    (void)head; (void)event;
    book->wake_s = 0;
    if (book->initialized != 0) return;
    book->limit = EXPLOREBOOK_DEFAULT_LIMIT;
    book->all_off = 1;
    book->initialized = 1;
}

void explorebook_book_on_clock_tick(explorebook_book *book, const ev_head *head, const clock_tick *event) {
    (void)head; (void)event;
    book->wake_s = 0;
}

void explorebook_book_on_clock_wake(explorebook_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

static void keep_refusal(explorebook_book *book, uint8_t reason) {
    if (reason != 0) book->last_refused_reason = reason;
}

void explorebook_book_on_judged(explorebook_book *book, const ev_head *head, const explore_judged *event, ev_bytes tail) {
    keep_refusal(book, explorebook_take_judged(book, head, event, tail));
}

void explorebook_book_on_found(explorebook_book *book, const ev_head *head, const explore_found *event, ev_bytes tail) {
    keep_refusal(book, explorebook_take_found(book, head, event, tail));
}

void explorebook_book_on_checked(explorebook_book *book, const ev_head *head, const explore_checked *event) {
    keep_refusal(book, explorebook_take_checked(book, head, event));
}

void explorebook_book_on_case_closed(explorebook_book *book, const ev_head *head, const explore_case_closed *event) {
    keep_refusal(book, explorebook_take_case_closed(book, head, event));
}

void explorebook_book_on_found_again(explorebook_book *book, const ev_head *head, const explore_found_again *event) {
    keep_refusal(book, explorebook_take_found_again(book, head, event));
}

void explorebook_book_on_rule_named(explorebook_book *book, const ev_head *head, const explore_rule_named *event) {
    keep_refusal(book, explorebook_take_rule_named(book, head, event));
}
