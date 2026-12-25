#include "apps/club/face/tests/invented/invented_calendar_internal.h"

#include <string.h>

typedef struct invented_calendar_ticket_spec {
    const char *name_en;
    const char *name_bg;
    int64_t price;
    uint8_t per_couple;
    uint8_t reserved[7];
} invented_calendar_ticket_spec;

typedef struct invented_calendar_content_spec {
    uint32_t number;
    uint32_t ticket_count;
    const char *djs;
    const char *dress_en;
    const char *dress_bg;
    const invented_calendar_ticket_spec *tickets;
} invented_calendar_content_spec;

static const char INVENTED_CALENDAR_DESC_EN[] = "Words of an example.";
static const char INVENTED_CALENDAR_DESC_BG[] = "Примерно описание.";
static const char INVENTED_CALENDAR_SHORT_BG[] = "Кратко описание.";

static const invented_calendar_ticket_spec INVENTED_CALENDAR_LAST_TICKETS[3] = {
    {"Ticket One Example", "Билет едно пример", 1000, 0, {0}},
    {"Ticket Two Example", "Билет две пример", 1500, 0, {0}},
    {"Ticket Three Example", "Билет три пример", 2500, 1, {0}}};

static const invented_calendar_ticket_spec INVENTED_CALENDAR_TONIGHT_TICKETS[3] = {
    {"Early Example", "Ранен пример", 1200, 0, {0}},
    {"Pair Example", "Двоен пример", 2200, 1, {0}},
    {"Late Example", "Късен пример", 1800, 0, {0}}};

static const invented_calendar_ticket_spec INVENTED_CALENDAR_NEXT_TICKETS[1] = {
    {"Pass Example", "Пропуск пример", 1500, 0, {0}}};

static const invented_calendar_content_spec INVENTED_CALENDAR_CONTENTS[4] = {
    {INVENTED_CALENDAR_ID_LAST, 3, "DJ One Example\nDJ Two Example", "Casual Example", "Облекло пример",
     INVENTED_CALENDAR_LAST_TICKETS},
    {INVENTED_CALENDAR_ID_TONIGHT, 3, "DJ One Example\nDJ Two Example", "Smart Example", "Облекло пример",
     INVENTED_CALENDAR_TONIGHT_TICKETS},
    {INVENTED_CALENDAR_ID_NEXT_SOLD_OUT, 1, "DJ Three Example", "Evening Example", "Вечерно пример",
     INVENTED_CALENDAR_NEXT_TICKETS},
    {INVENTED_CALENDAR_ID_LATER, 0, "DJ Five Example", "Open Example", "Свободно пример", NULL}};

static void invented_calendar_put_full_djs(char *dest, uint32_t capacity, uint16_t *length) {
    core_buf_t room;
    (void)core_buf_init(&room, dest, capacity);
    for (uint32_t index = 1u; index <= INVENTED_CALENDAR_FULL_DJS; index++) {
        if (index > 1u) {
            core_buf_put_char(&room, '\n');
        }
        core_buf_put_str(&room, core_str_from_cstr("DJ "));
        if (index < 10u) {
            core_buf_put_char(&room, '0');
        }
        core_buf_put_u64(&room, index);
        core_buf_put_str(&room, core_str_from_cstr(" Example"));
    }
    size_t used = core_buf_len(&room);
    *length = used <= UINT16_MAX ? used & UINT16_MAX : 0u;
}

static void invented_calendar_put_ticket_mode(const invented_calendar_field *field, uint8_t *length,
                                              invented_words words, uint32_t *turn) {
    if (words == INVENTED_HOSTILE || words == INVENTED_LONG) {
        uint32_t written = invented_calendar_pick_bytes(field->dest, field->capacity, words, turn);
        *length = written <= UINT8_MAX ? written & UINT8_MAX : 0u;
        return;
    }
    uint16_t written = invented_calendar_copy_field(field->dest, field->capacity, field->plain);
    *length = written <= UINT8_MAX ? written & UINT8_MAX : 0u;
}

static void invented_calendar_put_full_ticket(calendar_ticket_row *row, uint32_t index) {
    core_buf_t room;
    memset(row, 0, sizeof *row);
    row->price = 1000 + (int64_t)index * 100;
    (void)core_buf_init(&room, row->name_en, sizeof row->name_en);
    core_buf_put_str(&room, core_str_from_cstr("Ticket "));
    core_buf_put_u64(&room, index + 1u);
    core_buf_put_str(&room, core_str_from_cstr(" Example"));
    size_t used = core_buf_len(&room);
    row->en_len = used <= UINT8_MAX ? used & UINT8_MAX : 0u;
    (void)core_buf_init(&room, row->name_bg, sizeof row->name_bg);
    core_buf_put_str(&room, core_str_from_cstr("Билет "));
    core_buf_put_u64(&room, index + 1u);
    core_buf_put_str(&room, core_str_from_cstr(" пример"));
    used = core_buf_len(&room);
    row->bg_len = used <= UINT8_MAX ? used & UINT8_MAX : 0u;
}

static void invented_calendar_fill_tickets(venue_calendar_content_entry *entry,
                                           const invented_calendar_content_spec *spec, invented_words words,
                                           uint32_t *turn) {
    entry->has_tickets = 1u;
    for (uint32_t index = 0; index < spec->ticket_count; index++) {
        calendar_ticket_row *row = &entry->tickets[index];
        invented_calendar_field english = {row->name_en, sizeof row->name_en, 0u, spec->tickets[index].name_en};
        invented_calendar_field bulgarian = {row->name_bg, sizeof row->name_bg, 0u, spec->tickets[index].name_bg};
        row->price = spec->tickets[index].price;
        row->per_couple = spec->tickets[index].per_couple;
        invented_calendar_put_ticket_mode(&english, &row->en_len, words, turn);
        invented_calendar_put_ticket_mode(&bulgarian, &row->bg_len, words, turn);
    }
    entry->tickets_count = spec->ticket_count <= UINT8_MAX ? spec->ticket_count & UINT8_MAX : 0u;
}

static void invented_calendar_fill_content_texts(venue_calendar_content_entry *entry,
                                                 const invented_calendar_content_spec *spec, invented_words words,
                                                 uint32_t *turn) {
    invented_calendar_field desc_en = {entry->description_en, sizeof entry->description_en, 0u,
                                       INVENTED_CALENDAR_DESC_EN};
    invented_calendar_field desc_bg = {entry->description_bg, sizeof entry->description_bg, 0u,
                                       INVENTED_CALENDAR_DESC_BG};
    invented_calendar_field short_en = {entry->short_description_en, sizeof entry->short_description_en, 0u,
                                        INVENTED_CALENDAR_DESC_EN};
    invented_calendar_field short_bg = {entry->short_description_bg, sizeof entry->short_description_bg, 0u,
                                        INVENTED_CALENDAR_SHORT_BG};
    invented_calendar_field dress_en = {entry->dress_code, sizeof entry->dress_code, 0u, spec->dress_en};
    invented_calendar_field dress_bg = {entry->dress_code_bg, sizeof entry->dress_code_bg, 0u, spec->dress_bg};
    entry->description_en_bytes = invented_calendar_put_field(&desc_en, words, turn);
    entry->description_bg_bytes = invented_calendar_put_field(&desc_bg, words, turn);
    entry->short_description_en_bytes = invented_calendar_put_field(&short_en, words, turn);
    entry->short_description_bg_bytes = invented_calendar_put_field(&short_bg, words, turn);
    entry->dress_code_bytes = invented_calendar_put_field(&dress_en, words, turn);
    entry->dress_code_bg_bytes = invented_calendar_put_field(&dress_bg, words, turn);
}

static void invented_calendar_fill_djs(venue_calendar_content_entry *entry, const invented_calendar_content_spec *spec,
                                       invented_words words, uint32_t *turn) {
    if (words == INVENTED_FULL && spec->number == INVENTED_CALENDAR_ID_TONIGHT) {
        invented_calendar_put_full_djs(entry->djs, sizeof entry->djs, &entry->djs_bytes);
        return;
    }
    invented_calendar_field djs = {entry->djs, sizeof entry->djs, 0u, spec->djs};
    entry->djs_bytes = invented_calendar_put_field(&djs, words, turn);
}

static void invented_calendar_fill_full_extras(venue_calendar_content_entry *entry,
                                               const invented_calendar_content_spec *spec) {
    for (uint32_t index = spec->ticket_count; index < INVENTED_CALENDAR_FULL_TICKETS; index++) {
        invented_calendar_put_full_ticket(&entry->tickets[index], index);
    }
    entry->tickets_count = INVENTED_CALENDAR_FULL_TICKETS;
}

static void invented_calendar_fill_content(venue_calendar_content *content, const invented_calendar_content_spec *spec,
                                           invented_words words, uint32_t *turn) {
    if (content->n_entries >= VENUE_CALENDAR_CONTENT_CAP) {
        return;
    }
    venue_calendar_content_entry *entry = &content->entries[content->n_entries];
    memset(entry, 0, sizeof *entry);
    invented_calendar_write_event_id(spec->number, entry->event_id);
    entry->used = 1u;
    entry->has_content = 1u;
    invented_calendar_fill_djs(entry, spec, words, turn);
    invented_calendar_fill_content_texts(entry, spec, words, turn);
    if (spec->ticket_count > 0u) {
        invented_calendar_fill_tickets(entry, spec, words, turn);
    }
    if (words == INVENTED_FULL && spec->number == INVENTED_CALENDAR_ID_TONIGHT) {
        invented_calendar_fill_full_extras(entry, spec);
    }
    content->n_entries++;
}

void invented_calendar_fill_contents(venue_calendar_content *content, invented_words words, uint32_t *turn) {
    for (uint32_t index = 0; index < 4u; index++) {
        invented_calendar_fill_content(content, &INVENTED_CALENDAR_CONTENTS[index], words, turn);
    }
}
