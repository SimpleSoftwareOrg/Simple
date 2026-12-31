#include "lib/view/pagelook/tests/pagelook_kit.h"

#include <string.h>

#include "lib/view/pagelook/first_json.h"

enum { KIT_SHIFT = 1, KIT_NIGHT = 2, KIT_HELPER = 3, KIT_STEPS_MAX = 20, KIT_TEXT_BYTES = 16384, KIT_TEXTS = 4 };

const char look_kit_mark[] = "ZQ-HIDDEN-MARK";

static const rows_field kit_shift_columns[] = {
    {.name = "title", .shape = KIT_SHIFT, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = KIT_SHIFT, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "time_words", .shape = KIT_SHIFT, .key = 3, .kind = ROWS_COLUMN_WORDS},
    {.name = "position", .shape = KIT_SHIFT, .key = 4, .kind = ROWS_COLUMN_WORDS},
    {.name = "note", .shape = KIT_SHIFT, .key = 5, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table kit_shift_table = {.columns = kit_shift_columns, .shape = KIT_SHIFT, .column_count = 5};

static const rows_field kit_night_columns[] = {
    {.name = "event", .shape = KIT_NIGHT, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = KIT_NIGHT, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = KIT_NIGHT, .key = 3, .kind = ROWS_COLUMN_WORDS},
    {.name = "note", .shape = KIT_NIGHT, .key = 4, .kind = ROWS_COLUMN_WORDS},
    {.name = "open", .shape = KIT_NIGHT, .key = 5, .kind = ROWS_COLUMN_SWITCH},
    {.name = "id", .shape = KIT_NIGHT, .key = 6, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "name", .shape = KIT_HELPER, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "phone", .shape = KIT_HELPER, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "event", .shape = KIT_HELPER, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "id", .shape = KIT_HELPER, .key = 4, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_list kit_night_lists[] = {{.name = "helpers", .shape = KIT_HELPER, .parent = KIT_NIGHT}};
static const rows_table kit_night_table = {
    .columns = kit_night_columns, .lists = kit_night_lists, .shape = KIT_NIGHT, .column_count = 10, .list_count = 1};

static const screendoc_argument kit_night_arguments[] = {{.name = "brand", .least = 1, .most = 9}};
static const char *const kit_choose_title[] = {"title"};
static const screendoc_read kit_reads[KIT_READS] = {
    {.name = "rota.mine", .table = &kit_shift_table, .says = "title"},
    {.name = "diary.upcoming", .table = &kit_night_table, .says = "title", .choose = kit_choose_title, .choose_count = 1,
     .arguments = kit_night_arguments, .argument_count = 1},
};
static const char *const kit_open_takes[] = {"event"};
static const screendoc_press kit_presses[] = {{.name = "diary.open", .takes = kit_open_takes, .take_count = 1}};
static const screendoc_rules kit_rules = {.reads = kit_reads, .presses = kit_presses, .read_count = KIT_READS, .press_count = 1};

const pagelook_words look_kit_words[KIT_READS] = {
    {.source = "next", .name = "Your next shift", .area = "the rota", .calm = "No shift is known for you."},
    {.source = "nights", .name = "The coming nights", .area = "the calendar", .calm = "No nights are planned yet.", .one = "night", .many = "nights"},
};

static pagelook kit_look;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena[PAGELOOK_ARENA_BYTES];
static char kit_lines[KIT_LINES_BYTES];
static char kit_texts[KIT_TEXTS][KIT_TEXT_BYTES];
static uint32_t kit_turn;
static look_kit kit_all;

static void kit_put_shift(rows *builder, const look_kit_read *read) {
    rows_begin(builder, KIT_SHIFT);
    rows_text_data(builder, 1, core_str_from_cstr(read->title));
    rows_text_data(builder, 2, core_str_from_cstr("Tomorrow, Sat 27 Dec"));
    rows_text_data(builder, 3, core_str_from_cstr("22:00 to 05:00"));
    rows_text_data(builder, 4, core_str_from_cstr("Bar 2"));
    rows_text_data(builder, 5, core_str_from_cstr(read->hidden));
}

static void kit_put_helpers(rows *builder, const look_kit_read *read) {
    for (uint32_t index = 0; index < read->helpers; index++) {
        rows_begin(builder, KIT_HELPER);
        rows_text_data(builder, 1, core_str_from_cstr("Fern"));
        rows_text_data(builder, 2, core_str_from_cstr(read->hidden));
        rows_unsigned_data(builder, 3, index);
        rows_unsigned_data(builder, 4, 900 + index);
    }
}

static void kit_put_night(rows *builder, const look_kit_read *read, uint32_t index) {
    rows_begin(builder, KIT_NIGHT);
    rows_unsigned_data(builder, 1, index);
    rows_text_data(builder, 2, core_str_from_cstr(read->title));
    rows_text_data(builder, 3, core_str_from_cstr(index == 0 ? "Tonight, 22:00" : "Sat 27 Dec, 22:00"));
    rows_text_data(builder, 4, core_str_from_cstr(read->hidden));
    rows_text_data(builder, 6, core_str_from_cstr("n5"));
    if (read->odd && index == 1) {
        rows_text_data(builder, 5, core_str_from_cstr(read->hidden));
    } else {
        rows_unsigned_data(builder, 5, 1);
    }
    kit_put_helpers(builder, read);
}

static void kit_fill(rows *builder, const void *subject) {
    const look_kit_read *read = subject;
    bool shifts = read == &kit_all.reads[KIT_NEXT];
    uint32_t shown = read->count < read->asked ? read->count : read->asked;
    for (uint32_t index = 0; index < shown; index++) {
        if (shifts) {
            kit_put_shift(builder, read);
        } else {
            kit_put_night(builder, read, index);
        }
    }
    rows_rest(builder, shifts ? KIT_SHIFT : KIT_NIGHT, read->count - shown + read->rest);
}

static pagelook_state kit_read(void *context, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    look_kit *kit = context;
    look_kit_read *read = &kit->reads[source->read == &kit_reads[KIT_NEXT] ? KIT_NEXT : KIT_NIGHTS];
    rows_reply reply = {.fill = kit_fill, .subject = read};
    read->calls++;
    read->asked = source->rows;
    read->after = source->after;
    answer->before = read->before;
    answer->gone = read->gone;
    if (!json_get_i64(json_obj_get(source->arguments, core_str_from_cstr("brand")), &read->brand)) read->brand = 0;
    if (ask->number != kit->ask.number) return PAGELOOK_FAILED;
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGELOOK_FAILED;
    if (read->torn) answer->bytes--;
    return read->state;
}

static const pagelook_asks_ops kit_asks_ops = {.read = kit_read};

look_kit *pagelook_look_kit_begin(void) {
    kit_all = (look_kit){0};
    kit_all.page = (pagelook_page){.document = core_str_from_cstr((const char *)first_json), .screen = core_str_from_cstr("first"),
                                   .owners = core_str_from_cstr("Linden"), .rules = &kit_rules, .words = look_kit_words, .word_count = KIT_READS};
    kit_all.ask = (pagelook_ask){.route = core_str_from_cstr("/"), .title = core_str_from_cstr("Friday 26 December"), .number = 7,
                                 .read_at = core_str_from_cstr("23:40"), .person = core_str_from_cstr("Ash")};
    kit_all.asks = (pagelook_asks){.context = &kit_all, .ops = &kit_asks_ops};
    kit_all.reads[KIT_NEXT] = (look_kit_read){.title = "Winter Session", .hidden = look_kit_mark, .count = 1, .state = PAGELOOK_READ};
    kit_all.reads[KIT_NIGHTS] = (look_kit_read){.title = "Lantern Night", .hidden = look_kit_mark, .count = 3, .helpers = 1, .state = PAGELOOK_READ};
    return &kit_all;
}

pagelook *look_kit_look(size_t capacity) {
    memset(kit_arena, 0, sizeof kit_arena);
    return pagelook_open(&kit_look, kit_arena, capacity) ? &kit_look : NULL;
}

static bool kit_empty(const unsigned char *bytes, size_t count) {
    return count == 0 || (bytes[0] == 0 && memcmp(bytes, bytes + 1, count - 1) == 0);
}

bool look_kit_clean(size_t capacity) {
    return kit_empty(kit_arena, capacity) && kit_empty(kit_look.answer, sizeof kit_look.answer) &&
           kit_empty((const unsigned char *)kit_look.lines, sizeof kit_look.lines) &&
           kit_empty((const unsigned char *)kit_look.words, sizeof kit_look.words);
}

pagelook_turn look_kit_run(look_kit *kit, size_t capacity) {
    pagelook *look = look_kit_look(capacity);
    pagelook_turn turn = PAGELOOK_MORE;
    memset(kit_lines, 0, sizeof kit_lines);
    CORE_BUF_START(&kit->lines, kit_lines);
    kit->steps = 0;
    kit->most_calls = 0;
    if (!pagelook_begin(look, &kit->page, &kit->ask, &kit->asks)) return PAGELOOK_BROKEN;
    while (turn == PAGELOOK_MORE && kit->steps < KIT_STEPS_MAX) {
        uint32_t before = kit->reads[KIT_NEXT].calls + kit->reads[KIT_NIGHTS].calls;
        turn = pagelook_step(look, &kit->lines);
        uint32_t calls = kit->reads[KIT_NEXT].calls + kit->reads[KIT_NIGHTS].calls - before;
        if (calls > kit->most_calls) kit->most_calls = calls;
        kit->steps++;
    }
    return turn;
}

const char *pagelook_look_kit_lines(void) {
    return kit_lines;
}

bool look_kit_says(const char *words) {
    return strstr(kit_lines, words) != NULL;
}

uint32_t look_kit_count(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(kit_lines, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

bool look_kit_leaks(void) {
    size_t length = strlen(look_kit_mark);
    size_t left = sizeof kit_lines;
    for (const char *place = kit_lines; place != NULL && left >= length;) {
        if (memcmp(place, look_kit_mark, length) == 0) return true;
        left--;
        const char *next = memchr(place + 1, look_kit_mark[0], left);
        if (next != NULL) left -= (size_t)(next - place) - 1;
        place = next;
    }
    return false;
}

const char *look_kit_edited(const char *document, const char *old, const char *fresh) {
    const char *place = strstr(document, old);
    core_buf_t text;
    kit_turn = (kit_turn + 1) % KIT_TEXTS;
    if (place == NULL || !core_buf_init(&text, kit_texts[kit_turn], KIT_TEXT_BYTES)) return "";
    core_buf_put_str(&text, (core_str_t){document, (size_t)(place - document)});
    core_buf_put_str(&text, core_str_from_cstr(fresh));
    core_buf_put_str(&text, core_str_from_cstr(place + strlen(old)));
    return core_buf_cstr(&text);
}

const char *look_kit_document(const char *old, const char *fresh) {
    return look_kit_edited((const char *)first_json, old, fresh);
}
