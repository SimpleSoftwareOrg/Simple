#include <string.h>

#include "systems/posting/editorial/notices/notice_words.h"

enum { RANK_LAST = 18 };

static const uint32_t SUM_START = 2166136261u;
static const uint32_t SUM_STEP = 16777619u;

typedef struct writer {
    posting_view_buf *buf;
    const posting_view_facts *facts;
    const notice_words_list *list;
    notice_words_room *room;
    uint32_t told;
    uint32_t lines;
} writer;

static const uint8_t RANKS[POSTING_ALERT_MAX + 1] = {
    [POSTING_ALERT_CHANNEL_HALTED] = 1, [POSTING_ALERT_REFRESH_FAILED] = 2, [POSTING_ALERT_DESK_STOPPED] = 3,
    [POSTING_ALERT_REJECTED_AFTER] = 4, [POSTING_ALERT_PUB_ATTENTION] = 5, [POSTING_ALERT_UNKNOWN_GAVE_UP] = 6,
    [POSTING_ALERT_POST_GONE] = 7, [POSTING_ALERT_NOT_SEEN] = 8, [POSTING_ALERT_POST_FAILED] = 9,
    [POSTING_ALERT_APPROVAL_LOST] = 10, [POSTING_ALERT_POST_MISSED] = 11, [POSTING_ALERT_PUB_WAIT] = 12,
    [POSTING_ALERT_LOOK_FAILED] = 13, [POSTING_ALERT_MANUAL_PACK] = 14, [POSTING_ALERT_DRAFT_WAIT] = 15,
    [POSTING_ALERT_WEEK_BATCH_INCOMPLETE] = 16, [POSTING_ALERT_STAFF_BOT] = 17,
    [POSTING_ALERT_WEEK_CHANGED] = 18,
    [POSTING_ALERT_DESK_JOB] = RANK_LAST,
};

static const posting_alert_record *record_at(const writer *message, uint16_t slot) {
    return &message->facts->alerts->records[slot % POSTING_ALERTS_CAP];
}

static bool stops_channel(const posting_alert_record *record) {
    return record->kind == POSTING_ALERT_CHANNEL_HALTED || record->kind == POSTING_ALERT_REFRESH_FAILED;
}

static uint32_t sum_of(uint32_t sum, const char *bytes, size_t len) {
    for (size_t place = 0; place < len; place++) {
        sum = (sum ^ (unsigned char)bytes[place]) * SUM_STEP;
    }
    return sum;
}

static uint32_t cause_of(const writer *message, const posting_alert_record *record) {
    posting_view_buf part = {.data = message->room->part, .cap = sizeof message->room->part};
    const uint8_t head[2] = {record->kind, record->kind == POSTING_ALERT_DRAFT_WAIT ? 0u : record->channel};
    if (posting_alerts_not_sent(record)) return sum_of(SUM_STEP, (const char *)head, sizeof head);
    notice_words_put_what(&part, message->facts, record);
    posting_view_buf_raw(&part, "|", 1u);
    notice_words_put_step(&part, message->facts, record);
    return sum_of(sum_of(SUM_START, (const char *)head, sizeof head), part.data, part.used);
}

static notice_words_group *stop_of(const writer *message, const posting_alert_record *record) {
    if (record->kind != POSTING_ALERT_PUB_WAIT || record->reason != EDITORIAL_WAIT_AUTH_FAILED) return NULL;
    for (uint32_t index = 0; index < message->room->group_count; index++) {
        const posting_alert_record *stop = record_at(message, message->room->groups[index].slot);
        if (stops_channel(stop) && stop->channel == record->channel) return &message->room->groups[index];
    }
    return NULL;
}

static notice_words_group *group_with(const writer *message, uint8_t rank, uint32_t sum) {
    for (uint32_t index = 0; index < message->room->group_count; index++) {
        notice_words_group *group = &message->room->groups[index];
        if (group->rank == rank && group->sum == sum) return group;
    }
    return NULL;
}

static void add_to(const writer *message, uint16_t slot) {
    const posting_alert_record *record = record_at(message, slot);
    int64_t start = notice_words_start(message->facts, record);
    uint8_t rank = record->kind <= POSTING_ALERT_MAX ? RANKS[record->kind] : RANK_LAST;
    uint32_t sum = cause_of(message, record);
    notice_words_group *group = group_with(message, rank, sum);
    if (group == NULL) {
        group = &message->room->groups[message->room->group_count];
        *group = (notice_words_group){.sum = sum, .slot = slot, .rank = rank, .first_start = start,
                                       .is_line = posting_alerts_not_sent(record) ? 1u : 0u};
        message->room->group_count += 1u;
    }
    if (start > 0 && (group->first_start <= 0 || start < group->first_start)) group->first_start = start;
    group->count += 1u;
}

static void gather(const writer *message) {
    uint32_t count = message->list->count < POSTING_ALERTS_CAP ? message->list->count : POSTING_ALERTS_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (stops_channel(record_at(message, message->list->slots[index]))) add_to(message, message->list->slots[index]);
    }
    for (uint32_t index = 0; index < count; index++) {
        const posting_alert_record *record = record_at(message, message->list->slots[index]);
        notice_words_group *stop = stop_of(message, record);
        if (stop != NULL) stop->waiting += 1u;
        else if (!stops_channel(record)) add_to(message, message->list->slots[index]);
    }
}

static notice_words_group *next_group(const writer *message) {
    notice_words_group *best = NULL;
    for (uint32_t index = 0; index < message->room->group_count; index++) {
        notice_words_group *group = &message->room->groups[index];
        if (group->used != 0 || (best != NULL && group->rank > best->rank)) continue;
        if (best == NULL || group->rank < best->rank || group->first_start < best->first_start) best = group;
    }
    return best;
}

static void end_sentence(posting_view_buf *buf) {
    if (buf->used > 0 && buf->data[buf->used - 1u] == '.') return;
    posting_view_buf_raw(buf, ".", 1u);
}

static void put_many(const writer *message, const notice_words_group *group) {
    const posting_alert_record *record = record_at(message, group->slot);
    if (record->kind != POSTING_ALERT_DRAFT_WAIT && record->channel != 0) {
        notice_words_put_channel(message->buf, message->facts, record->channel);
        posting_view_buf_cstr(message->buf, ", ");
    }
    posting_view_buf_u64(message->buf, group->count);
    posting_view_buf_cstr(message->buf, " posts");
    if (group->first_start <= 0) return;
    posting_view_buf_cstr(message->buf, ", the first event on ");
    notice_words_put_time(message->buf, message->facts, group->first_start);
}

static void put_who(const writer *message, const notice_words_group *group) {
    const posting_alert_record *record = record_at(message, group->slot);
    if (stops_channel(record) || group->is_line != 0 || record->kind == POSTING_ALERT_WEEK_BATCH_INCOMPLETE) {
        notice_words_put_channel(message->buf, message->facts, record->channel);
    } else if (group->count > 1u) {
        put_many(message, group);
    } else {
        notice_words_put_place(message->buf, message->facts, record);
        notice_words_put_planned(message->buf, message->facts, record);
    }
}

static void put_line(const writer *message, const notice_words_group *group) {
    const posting_alert_record *record = record_at(message, group->slot);
    put_who(message, group);
    posting_view_buf_cstr(message->buf, ": ");
    notice_words_put_what(message->buf, message->facts, record);
    if (group->waiting > 0) {
        posting_view_buf_cstr(message->buf, "; posts that wait for it: ");
        posting_view_buf_u64(message->buf, group->waiting);
    }
    end_sentence(message->buf);
    posting_view_buf_cstr(message->buf, " Next: ");
    notice_words_put_step(message->buf, message->facts, record);
    end_sentence(message->buf);
    posting_view_buf_raw(message->buf, "\n", 1u);
}

static uint32_t alerts_in(const notice_words_group *group) {
    return group->is_line != 0 ? 1u : group->count + group->waiting;
}

static uint32_t alerts_of(const writer *message) {
    uint32_t total = 0u;
    for (uint32_t index = 0; index < message->room->group_count; index++) total += alerts_in(&message->room->groups[index]);
    return total;
}

static void try_line(writer *message, notice_words_group *group) {
    size_t mark = message->buf->used;
    group->used = 1u;
    put_line(message, group);
    if (message->buf->overflow || message->buf->used + NOTICE_WORDS_END_ROOM > message->buf->cap) {
        message->buf->used = mark;
        message->buf->overflow = false;
        return;
    }
    message->told += alerts_in(group);
    message->lines += 1u;
}

static void put_unsure(const writer *message) {
    if (message->list->unsure == 0u) return;
    posting_view_buf_cstr(message->buf, "An earlier message (alerts: ");
    posting_view_buf_u64(message->buf, message->list->unsure);
    posting_view_buf_cstr(message->buf, ") may not have arrived. Next: ask for alerts.\n");
}

static void put_end(const writer *message) {
    uint32_t left = alerts_of(message) - message->told;
    if (left > 0) {
        posting_view_buf_cstr(message->buf, message->lines > 0 ? "And " : "New alerts: ");
        posting_view_buf_u64(message->buf, left);
        posting_view_buf_cstr(message->buf, message->lines > 0 ? " more: ask for alerts.\n" : ", ask for alerts.\n");
    }
    posting_view_buf_cstr(message->buf, "Open in all: ");
    posting_view_buf_u64(message->buf, message->list->open_total);
    posting_view_buf_cstr(message->buf, ".");
}

void notice_words_write(posting_view_buf *buf, const posting_view_facts *facts, const notice_words_list *list,
                        notice_words_room *room) {
    writer message = {.buf = buf, .facts = facts, .list = list, .room = room};
    memset(room, 0, sizeof *room);
    gather(&message);
    put_unsure(&message);
    while (message.lines < NOTICE_WORDS_LINES_MAX) {
        notice_words_group *group = next_group(&message);
        if (group == NULL) break;
        try_line(&message, group);
    }
    put_end(&message);
}
