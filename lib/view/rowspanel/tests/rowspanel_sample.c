#include "lib/view/rowspanel/tests/rowspanel_sample.h"

enum { SAMPLE_ROWS = 4, SAMPLE_GOOD_FOR = 60000 };

typedef struct sample_row {
    const char *key;
    const char *title;
    const char *note;
    const char *label;
    const char *time;
    rowspanel_state state;
    uint32_t count;
    uint16_t share;
    uint16_t due;
    uint8_t has;
    uint8_t reserved[11];
} sample_row;

typedef struct sample_list {
    const char *title;
    const char *says;
    const char *empty;
    const char *open;
    const char *all;
    const sample_row *rows;
    uint32_t count;
    rowspanel_thing thing;
} sample_list;

static const char *const sample_words[ROWSPANEL_STATES] = {
    [ROWSPANEL_ASKS] = "Needs you",
    [ROWSPANEL_REVIEW] = "To look at",
    [ROWSPANEL_BROKEN] = "Broken",
    [ROWSPANEL_STUCK] = "Stuck",
    [ROWSPANEL_RUNS] = "Runs",
    [ROWSPANEL_WAITS] = "Waits",
    [ROWSPANEL_DONE] = "Done",
    [ROWSPANEL_UNKNOWN] = "No news",
};

static rowspanel_room sample_room;
static rowspanel_row sample_now[SAMPLE_ROWS];

static core_str_t sample_text(const char *words) {
    return core_str_from_cstr(words);
}

static void sample_fill(const sample_row *from, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const sample_row *row = &from[index];
        sample_now[index] = (rowspanel_row){
            .key = sample_text(row->key),
            .title = sample_text(row->title),
            .note = sample_text(row->note),
            .label = sample_text(row->label),
            .time = sample_text(row->time),
            .count = row->count,
            .share = row->share,
            .due = row->due,
            .state = row->state,
            .has = row->has,
        };
    }
}

static const rowspanel_column sample_columns[] = {
    {.title = {.ptr = "Name", .len = 4}, .field = ROWSPANEL_TITLE},
    {.title = {.ptr = "State", .len = 5}, .field = ROWSPANEL_LABEL},
    {.title = {.ptr = "Since", .len = 5}, .field = ROWSPANEL_TIME},
};

static uint32_t sample_draw(panels_pen *pen, const void *context, const sample_list *from) {
    const rowspanel_sample *sample = context;
    bool table = sample->form == ROWSPANEL_TABLE;
    rowspanel_list list = {
        .title = sample_text(from->title), .says = sample_text(from->says),   .empty = sample_text(from->empty),
        .open = sample_text(from->open),   .all = sample_text(from->all),     .rows = sample_now,
        .row_count = from->count,          .total = from->count,              .columns = sample_columns,
        .form = sample->form,              .thing = from->thing,              .more = sample_text("# more"),
        .news = {ROWSPANEL_SAMPLE_HEARD, sample->now, SAMPLE_GOOD_FOR},
    };
    sample_fill(from->rows, from->count);
    for (uint32_t state = 0; state < ROWSPANEL_STATES; state++) list.words[state] = sample_text(sample_words[state]);
    list.unknown = sample_text("No news from here since 14:02");
    list.column_count = table ? sizeof sample_columns / sizeof *sample_columns : 0;
    if (table) list.open.len = 0;
    return rowspanel_draw(pen, &list, &sample_room);
}

static uint32_t sample_machines(panels_pen *pen, const void *context) {
    static const sample_row rows[] = {
        {"m-1", "Machine a", "4 of 16 at work", "", "", ROWSPANEL_CALM, .share = 250, .has = ROWSPANEL_HAS_SHARE},
        {"m-2", "Machine b", "The disk does not answer", "", "12 min", ROWSPANEL_BROKEN, .has = 0},
        {"m-3", "Machine c", "16 of 16 at work", "", "", ROWSPANEL_RUNS, .share = 1000, .has = ROWSPANEL_HAS_SHARE},
    };
    static const sample_list list = {
        .title = "Machines",
        .says = "1 of 3 machines is broken",
        .empty = "No machine is set up",
        .open = "machines.open",
        .all = "machines.all",
        .rows = rows,
        .count = sizeof rows / sizeof *rows,
        .thing = ROWSPANEL_MACHINE,
    };
    return sample_draw(pen, context, &list);
}

static uint32_t sample_accounts(panels_pen *pen, const void *context) {
    static const sample_row rows[] = {
        {"a-1", "Account one", "Goes on as planned", "", "until 18:00", ROWSPANEL_CALM,
         .share = 420, .due = 500, .has = ROWSPANEL_HAS_SHARE | ROWSPANEL_HAS_DUE},
        {"a-2", "Account two", "Until the evening", "Rests", "", ROWSPANEL_WAITS, .has = 0},
    };
    static const sample_list list = {
        .title = "Accounts",
        .says = "Both accounts are well",
        .empty = "No account is set up",
        .open = "accounts.open",
        .all = "accounts.all",
        .rows = rows,
        .count = sizeof rows / sizeof *rows,
        .thing = ROWSPANEL_ACCOUNT,
    };
    return sample_draw(pen, context, &list);
}

static uint32_t sample_runs(panels_pen *pen, const void *context) {
    static const sample_row rows[] = {
        {"r-1", "Paint the fence", "", "", "4 min", ROWSPANEL_RUNS, .has = 0},
        {"r-2", "Water the garden", "Which bed comes first?", "", "1 min", ROWSPANEL_ASKS, .has = 0},
        {"r-3", "Oil the gate", "", "", "20 min", ROWSPANEL_DONE, .has = 0},
    };
    static const sample_list list = {
        .title = "Runs",
        .says = "1 run needs you",
        .empty = "Nothing runs",
        .open = "runs.open",
        .all = "runs.all",
        .rows = rows,
        .count = sizeof rows / sizeof *rows,
        .thing = ROWSPANEL_ITEM,
    };
    return sample_draw(pen, context, &list);
}

static uint32_t sample_alarms(panels_pen *pen, const void *context) {
    static const sample_row rows[] = {
        {"w-1", "The kettle is cold", "Since the morning", "", "5 h", ROWSPANEL_STUCK, .has = 0},
    };
    static const sample_list list = {
        .title = "Alarms",
        .says = "1 alarm is open",
        .empty = "No alarm is open",
        .open = "alarms.open",
        .all = "alarms.all",
        .rows = rows,
        .count = sizeof rows / sizeof *rows,
        .thing = ROWSPANEL_ITEM,
    };
    return sample_draw(pen, context, &list);
}

static uint32_t sample_queue(panels_pen *pen, const void *context) {
    static const sample_row rows[] = {
        {"q-1", "Fix the shed", "", "", "", ROWSPANEL_WAITS, .has = 0},
        {"q-2", "Sweep the yard", "", "", "", ROWSPANEL_WAITS, .has = 0},
    };
    static const sample_list list = {
        .title = "Queue",
        .says = "2 things wait",
        .empty = "Nothing waits",
        .open = "queue.open",
        .all = "queue.all",
        .rows = rows,
        .count = sizeof rows / sizeof *rows,
        .thing = ROWSPANEL_ITEM,
    };
    return sample_draw(pen, context, &list);
}

static uint32_t sample_folders(panels_pen *pen, const void *context) {
    static const sample_row rows[] = {
        {"f-1", "Pictures of May", "", "", "2 h", ROWSPANEL_REVIEW, .count = 12, .has = ROWSPANEL_HAS_COUNT},
        {"f-2", "Pictures of June", "", "", "1 h", ROWSPANEL_REVIEW, .count = 0, .has = ROWSPANEL_HAS_COUNT},
    };
    static const sample_list list = {
        .title = "Folders",
        .says = "2 folders are ready to look at",
        .empty = "No folder is there",
        .open = "folders.open",
        .all = "folders.all",
        .rows = rows,
        .count = sizeof rows / sizeof *rows,
        .thing = ROWSPANEL_FOLDER,
    };
    return sample_draw(pen, context, &list);
}

const panels_row rowspanel_sample_rows[ROWSPANEL_SAMPLE_LISTS] = {
    {.name = "machines", .title = "Machines", .draw = sample_machines, .parts_max = ROWSPANEL_PARTS_MAX},
    {.name = "accounts", .title = "Accounts", .draw = sample_accounts, .parts_max = ROWSPANEL_PARTS_MAX},
    {.name = "runs", .title = "Runs", .draw = sample_runs, .parts_max = ROWSPANEL_PARTS_MAX},
    {.name = "alarms", .title = "Alarms", .draw = sample_alarms, .parts_max = ROWSPANEL_PARTS_MAX},
    {.name = "queue", .title = "Queue", .draw = sample_queue, .parts_max = ROWSPANEL_PARTS_MAX},
    {.name = "folders", .title = "Folders", .draw = sample_folders, .parts_max = ROWSPANEL_PARTS_MAX},
};
