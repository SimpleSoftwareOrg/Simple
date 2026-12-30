#include "lib/view/screendoc/tests/screendoc_kit.h"

#include <string.h>

enum { KIT_TEXT_BYTES = 65536, KIT_TEXTS = 16 };

enum {
    ALERT = 1, ALERT_STEP, WAITING, WAITING_PICTURE, WAITING_NOTE, WAITING_LOOK, WAITING_NEED, SHIFT, NIGHT, CHANNEL, CHANNEL_ON, CHANNEL_OFF,
    CHANNEL_STOPPED, CHANNEL_STEP, CHANNEL_SWITCH, WEEK, WEEK_POST, WEEK_READY, WEEK_WAIT, WEEK_TROUBLE
};

static const rows_field kit_alert_columns[] = {
    {.name = "alert", .shape = ALERT, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "kind", .shape = ALERT, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "channel", .shape = ALERT, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "what", .shape = ALERT, .key = 4, .kind = ROWS_COLUMN_WORDS},
    {.name = "why", .shape = ALERT, .key = 5, .kind = ROWS_COLUMN_WORDS},
    {.name = "id", .shape = ALERT, .key = 6, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "words", .shape = ALERT_STEP, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "step", .shape = ALERT_STEP, .key = 2, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "id", .shape = ALERT_STEP, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_list kit_alert_lists[] = {
    {.name = "steps", .shape = ALERT_STEP, .parent = ALERT},
};
static const rows_table kit_alert_table = {
    .columns = kit_alert_columns, .shape = ALERT, .column_count = 9, .lists = kit_alert_lists, .list_count = 1};

static const rows_field kit_waiting_columns[] = {
    {.name = "post", .shape = WAITING, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "content_hash", .shape = WAITING, .key = 2, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "channel", .shape = WAITING, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "channel_name", .shape = WAITING, .key = 4, .kind = ROWS_COLUMN_WORDS},
    {.name = "title", .shape = WAITING, .key = 5, .kind = ROWS_COLUMN_WORDS},
    {.name = "beginning", .shape = WAITING, .key = 6, .kind = ROWS_COLUMN_WORDS},
    {.name = "goes_out", .shape = WAITING, .key = 7, .kind = ROWS_COLUMN_WORDS},
    {.name = "id", .shape = WAITING, .key = 8, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "picture", .shape = WAITING_PICTURE, .key = 1, .kind = ROWS_COLUMN_PICTURE},
    {.name = "picture_words", .shape = WAITING_PICTURE, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = WAITING_NOTE, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "words", .shape = WAITING_LOOK, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "words_long", .shape = WAITING_LOOK, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "post", .shape = WAITING_LOOK, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "content_hash", .shape = WAITING_LOOK, .key = 4, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "id", .shape = WAITING_LOOK, .key = 5, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = WAITING_NEED, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list kit_waiting_lists[] = {
    {.name = "pictures", .shape = WAITING_PICTURE, .parent = WAITING},
    {.name = "picture_note", .shape = WAITING_NOTE, .parent = WAITING},
    {.name = "look", .shape = WAITING_LOOK, .parent = WAITING},
    {.name = "needs", .shape = WAITING_NEED, .parent = WAITING},
};
static const rows_table kit_waiting_table = {
    .columns = kit_waiting_columns, .shape = WAITING, .column_count = 17, .lists = kit_waiting_lists, .list_count = 4};

static const rows_field kit_shift_columns[] = {
    {.name = "title", .shape = SHIFT, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = SHIFT, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "time_words", .shape = SHIFT, .key = 3, .kind = ROWS_COLUMN_WORDS},
    {.name = "position", .shape = SHIFT, .key = 4, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table kit_shift_table = {
    .columns = kit_shift_columns, .shape = SHIFT, .column_count = 4};

static const rows_field kit_night_columns[] = {
    {.name = "title", .shape = NIGHT, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = NIGHT, .key = 2, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table kit_night_table = {
    .columns = kit_night_columns, .shape = NIGHT, .column_count = 2};

static const rows_field kit_channel_columns[] = {
    {.name = "channel_name", .shape = CHANNEL, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "last_words", .shape = CHANNEL, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "next_words", .shape = CHANNEL, .key = 3, .kind = ROWS_COLUMN_WORDS},
    {.name = "channel", .shape = CHANNEL, .key = 4, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "id", .shape = CHANNEL, .key = 5, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = CHANNEL_STOPPED, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "words", .shape = CHANNEL_STEP, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "step", .shape = CHANNEL_STEP, .key = 2, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "id", .shape = CHANNEL_STEP, .key = 3, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "words", .shape = CHANNEL_SWITCH, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "channel", .shape = CHANNEL_SWITCH, .key = 2, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "enabled", .shape = CHANNEL_SWITCH, .key = 3, .kind = ROWS_COLUMN_SWITCH},
    {.name = "id", .shape = CHANNEL_SWITCH, .key = 4, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_list kit_channel_lists[] = {
    {.name = "on", .shape = CHANNEL_ON, .parent = CHANNEL},
    {.name = "off", .shape = CHANNEL_OFF, .parent = CHANNEL},
    {.name = "stopped", .shape = CHANNEL_STOPPED, .parent = CHANNEL},
    {.name = "steps", .shape = CHANNEL_STEP, .parent = CHANNEL},
    {.name = "switch", .shape = CHANNEL_SWITCH, .parent = CHANNEL},
};
static const rows_table kit_channel_table = {
    .columns = kit_channel_columns, .shape = CHANNEL, .column_count = 13, .lists = kit_channel_lists, .list_count = 5};

static const rows_field kit_week_columns[] = {
    {.name = "title", .shape = WEEK, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = WEEK, .key = 2, .kind = ROWS_COLUMN_WORDS},
    {.name = "channel_name", .shape = WEEK_POST, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "id", .shape = WEEK_POST, .key = 2, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = WEEK_READY, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = WEEK_WAIT, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = WEEK_TROUBLE, .key = 1, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list kit_week_lists[] = {
    {.name = "posts", .shape = WEEK_POST, .parent = WEEK},
    {.name = "ready", .shape = WEEK_READY, .parent = WEEK_POST},
    {.name = "wait", .shape = WEEK_WAIT, .parent = WEEK_POST},
    {.name = "trouble", .shape = WEEK_TROUBLE, .parent = WEEK_POST},
};
static const rows_table kit_week_table = {
    .columns = kit_week_columns, .shape = WEEK, .column_count = 7, .lists = kit_week_lists, .list_count = 4};

static const char *const kit_choose_alerts[] = {"channel", "kind"};
static const char *const kit_choose_channel[] = {"channel"};
static const screendoc_argument kit_week_arguments[] = {{.name = "days", .least = 1, .most = 14}};

static const screendoc_read kit_reads[] = {
    {.name = "desk.alerts", .table = &kit_alert_table, .says = "what", .choose = kit_choose_alerts, .choose_count = 2},
    {.name = "desk.waiting", .table = &kit_waiting_table, .says = "title", .choose = kit_choose_channel, .choose_count = 1},
    {.name = "rota.mine", .table = &kit_shift_table, .says = "title"},
    {.name = "diary.upcoming", .table = &kit_night_table, .says = "title"},
    {.name = "desk.status", .table = &kit_channel_table, .says = "channel_name", .choose = kit_choose_channel, .choose_count = 1},
    {.name = "desk.week", .table = &kit_week_table, .says = "title", .arguments = kit_week_arguments, .argument_count = 1},
};
static const rows_closed kit_closed[] = {
    {.tool = "cases", .why = "every look at it is written down."},
    {.tool = "bookings", .why = "nobody decided yet who may see this."},
    {.tool = "rota", .except = "rota.mine", .why = "nobody decided yet who may see this."},
};
static const char *const kit_takes_approve[] = {"post", "content_hash"};
static const char *const kit_takes_withdraw[] = {"post", "content_hash"};
static const char *const kit_takes_switch[] = {"channel", "enabled"};
static const char *const kit_takes_step[] = {"step"};
static const char *const kit_takes_words[] = {"title", "pictures"};
static const char *const kit_takes_open[] = {"screen"};
static const screendoc_press kit_presses[] = {
    {.name = "desk.approve", .takes = kit_takes_approve, .word = "Approve", .says = "words", .shown = "content_hash", .take_count = 2},
    {.name = "desk.switch", .takes = kit_takes_switch, .take_count = 2},
    {.name = "screens.step", .takes = kit_takes_step, .take_count = 1},
    {.name = "screens.open", .takes = kit_takes_open, .take_count = 1, .names_screen = true},
    {.name = "desk.tell", .takes = kit_takes_words, .take_count = 2},
    {.name = "desk.withdraw", .takes = kit_takes_withdraw, .word = "Withdraw", .shown = "content_hash", .take_count = 2},
};
static const char *const kit_links[] = {"staff", "keys"};
const screendoc_rules screendoc_kit_rules = {.reads = kit_reads, .closed = kit_closed, .presses = kit_presses, .links = kit_links, .read_count = 6,
                                             .closed_count = 3, .press_count = 6, .link_count = 2, .moves = true};

static char kit_texts[KIT_TEXTS][KIT_TEXT_BYTES];
static uint32_t kit_turn;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena[SCREENDOC_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_data_arena[4 * SCREENDOC_ARENA_BYTES];
static char kit_reasons[SCREENDOC_REASONS_BYTES];
static screendoc kit_doc;

static core_buf_t screendoc_kit_text(void) {
    core_buf_t text = {0};
    kit_turn = (kit_turn + 1) % KIT_TEXTS;
    CORE_BUF_START(&text, kit_texts[kit_turn]);
    return text;
}

static void screendoc_kit_put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

const char *screendoc_kit_edited(const char *document, screendoc_kit_edit edit) {
    core_buf_t text = screendoc_kit_text();
    const char *place = strstr(document, edit.old);
    if (place == NULL || strstr(place + 1, edit.old) != NULL) return "the edit does not fit exactly one place";
    core_buf_put(&text, document, (size_t)(place - document));
    screendoc_kit_put(&text, edit.fresh);
    screendoc_kit_put(&text, place + strlen(edit.old));
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}

const char *screendoc_kit_joined(const char *first, const char *second, const char *third) {
    core_buf_t text = screendoc_kit_text();
    screendoc_kit_put(&text, first);
    screendoc_kit_put(&text, second);
    screendoc_kit_put(&text, third);
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}

const char *screendoc_kit_repeated(const char *unit, uint32_t count) {
    core_buf_t text = screendoc_kit_text();
    for (uint32_t index = 0; index < count; index++) {
        for (const char *letter = unit; *letter != '\0'; letter++) {
            if (*letter == '#') {
                core_buf_put_u64(&text, index);
            } else {
                core_buf_put_char(&text, *letter);
            }
        }
    }
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}

const char *screendoc_kit_sum(void) {
    enum { DOUBLED = 4 };
    const char *sum = "juiAdd(a:1,b:2)";
    for (uint32_t turn = 0; turn < DOUBLED; turn++) {
        sum = screendoc_kit_joined(screendoc_kit_joined("juiAdd(a:", sum, ",b:"), sum, ")");
    }
    return screendoc_kit_joined("${formatNumber(value:", sum, ")}");
}

const char *screendoc_kit_heavy(uint32_t texts) {
    const char *part = "{\"@call\":\"formatString\",\"args\":{\"value\":\"";
    const char *text = screendoc_kit_joined(",{\"id\":\"t#\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":", part, screendoc_kit_sum());
    const char *each = screendoc_kit_repeated(screendoc_kit_joined(text, "\"}}}", ""), texts);
    const char *head = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[", screendoc_kit_repeated("\"t#\",", texts), "\"end\"]}");
    return screendoc_kit_small("", screendoc_kit_joined(head, each, ",{\"id\":\"end\",\"component\":\"Divider\"}"));
}

static void kit_letter(core_buf_t *text, char letter) {
    if (letter == '\'') core_buf_put_char(text, '"');
    else core_buf_put_char(text, letter);
}

static void kit_quoted(core_buf_t *text, const char *said) {
    for (const char *letter = said; *letter != '\0'; letter++) kit_letter(text, *letter);
}

static void kit_shape(core_buf_t *text, const screendoc_kit_shape *shape) {
    for (const char *letter = shape->pattern; *letter != '\0'; letter++) {
        if (*letter == '^') kit_quoted(text, shape->name);
        else if (*letter == '<') kit_quoted(text, shape->first);
        else if (*letter == '>') kit_quoted(text, shape->second);
        else kit_letter(text, *letter);
    }
}

const char *screendoc_kit_shaped(const screendoc_kit_shape *shapes, size_t count) {
    core_buf_t text = screendoc_kit_text();
    for (size_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&text, ',');
        kit_shape(&text, &shapes[index]);
    }
    return core_buf_overflow(&text) ? "too long" : core_buf_cstr(&text);
}

const char *screendoc_kit_small(const char *sources, const char *parts) {
    const char *head = screendoc_kit_joined(
        "{\"surfaceId\":\"today\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
        "{\"extensions\":{\"simple_screen\":{\"title\":\"Today\",\"icon\":\"home\",\"sources\":{",
        sources, "}}}},\"components\":[");
    return screendoc_kit_joined(head, parts, "]}");
}

const char *screendoc_kit_reasons(const char *document, const char *screen) {
    return screendoc_kit_judged(&screendoc_kit_rules, document, screen);
}

static const char kit_too_long[] = "the reasons do not fit";
static const char kit_differ[] = "the answer and the reasons differ";

bool screendoc_kit_broke(const char *said) {
    return strcmp(said, kit_too_long) == 0 || strcmp(said, kit_differ) == 0;
}

const char *screendoc_kit_judged(const screendoc_rules *rules, const char *document, const char *screen) {
    core_arena_t arena;
    core_buf_t reasons;
    screendoc_input input = {.text = core_str_from_cstr(document), .screen = core_str_from_cstr(screen), .rules = rules, .arena = &arena};
    if (!core_arena_init(&arena, kit_arena, sizeof kit_arena) || !core_buf_init(&reasons, kit_reasons, sizeof kit_reasons)) return "no room";
    bool sound = screendoc_check(&kit_doc, &input, &reasons);
    if (core_buf_overflow(&reasons)) return kit_too_long;
    return sound == (core_buf_len(&reasons) == 0) ? core_buf_cstr(&reasons) : kit_differ;
}

screendoc *screendoc_kit_read(void) {
    return &kit_doc;
}

screendoc_feed screendoc_kit_feed(const char *data) {
    screendoc_feed feed = {0};
    core_arena_t arena;
    if (!core_arena_init(&arena, kit_data_arena, sizeof kit_data_arena)) return feed;
    if (json_parse(&arena, core_str_from_cstr(data), NULL, (json_output_t){&feed.data, NULL}) != JSON_OK) return feed;
    memset(feed.rows, SCREENDOC_ROWS_MAX, sizeof feed.rows);
    return feed;
}

bool screendoc_kit_holds(const char *text, const char *part) {
    return strstr(text, part) != NULL;
}
