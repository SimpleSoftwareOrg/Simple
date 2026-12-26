#include "lib/view/findlist/tests/findlist_kit.h"

typedef struct kit_action {
    const char *name;
    const char *title;
    const char *words;
    const char *keys;
    const char *arguments;
    const char *page;
    uint32_t right;
    bool can_be_undone;
    uint8_t reserved[3];
} kit_action;

typedef struct kit_place {
    const char *name;
    const char *title;
    const char *words;
    const char *note;
    bool open;
    uint8_t reserved[7];
} kit_place;

static const kit_action kit_action_words[FINDLIST_KIT_ACTIONS] = {
    {.name = "stop_release",
     .title = "Stop the release",
     .words = "halt deploy",
     .keys = "Ctrl+.",
     .arguments = "release=12",
     .right = FINDLIST_KIT_LEAD,
     .can_be_undone = true},
    {.name = "stop_run",
     .title = "Stop a run",
     .words = "cancel halt",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "send_back",
     .title = "Send the release back",
     .words = "undo roll-back",
     .right = FINDLIST_KIT_LEAD,
     .can_be_undone = true},
    {.name = "release_all",
     .title = "Release to everybody",
     .words = "ship deploy",
     .keys = "Ctrl+Enter",
     .arguments = "release=12",
     .page = "release_page",
     .right = FINDLIST_KIT_LEAD},
    {.name = "delete_request",
     .title = "Delete a request",
     .words = "remove erase",
     .page = "request_page",
     .right = FINDLIST_KIT_WORKER},
    {.name = "new_request",
     .title = "New request",
     .words = "add create",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "pause_line",
     .title = "Pause the line",
     .words = "wait stop",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "night",
     .title = "Nachtschicht starten",
     .words = "Übernacht",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "check_day",
     .title = "Abschluss prüfen",
     .words = "Tagesabschluss",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "close_street",
     .title = "Straße sperren",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "stop_machine",
     .title = "Спри машината",
     .words = "стоп",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "check_stock",
     .title = "Провери наличността",
     .words = "склад ёмкость",
     .right = FINDLIST_KIT_WORKER,
     .can_be_undone = true},
    {.name = "lost_page", .title = "Empty the archive", .right = FINDLIST_KIT_LEAD}};

static const kit_place kit_screen_words[FINDLIST_KIT_SCREENS] = {
    {.name = "overview", .title = "Overview"},
    {.name = "machines", .title = "Machines", .words = "computers"},
    {.name = "releases", .title = "Releases", .note = "3 today"},
    {.name = "cologne", .title = "Übersicht Köln"},
    {.name = "till", .title = "Каса"}};

static const kit_place kit_panel_words[FINDLIST_KIT_PANELS] = {
    {.name = "runs", .title = "Runs", .open = true},
    {.name = "alarms", .title = "Alarms", .words = "trouble"},
    {.name = "cost", .title = "Cost", .words = "money", .open = true},
    {.name = "releases", .title = "Release notes"},
    {.name = "machines", .title = "Машини"},
    {.name = "sizes", .title = "Größen"}};

static const kit_place kit_found_words[FINDLIST_KIT_FOUND] = {
    {.name = "request214", .title = "Request 214", .note = "a button is too small"},
    {.name = "stop_release", .title = "Request 187"}};

const findlist_kit_person findlist_kit_lead = {.rights = FINDLIST_KIT_WORKER | FINDLIST_KIT_LEAD};
const findlist_kit_person findlist_kit_worker = {.rights = FINDLIST_KIT_WORKER};
findlist_room findlist_kit_room;
findlist_rows findlist_kit_rows;

static findlist_action kit_actions[FINDLIST_KIT_ACTIONS];
static findlist_place kit_screens[FINDLIST_KIT_SCREENS];
static findlist_place kit_panels[FINDLIST_KIT_PANELS];
static findlist_place kit_found[FINDLIST_KIT_FOUND];
static char kit_line[FINDLIST_KIT_TEXT];

static findlist_places kit_places(const kit_place *words, findlist_place *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        rows[index] = (findlist_place){.name = core_str_from_cstr(words[index].name), .title = core_str_from_cstr(words[index].title)};
        rows[index].words = core_str_from_cstr(words[index].words);
        rows[index].note = core_str_from_cstr(words[index].note);
        rows[index].open = words[index].open;
    }
    return (findlist_places){.rows = rows, .count = count};
}

static void kit_fill_actions(void) {
    for (uint32_t index = 0; index < FINDLIST_KIT_ACTIONS; index++) {
        const kit_action *words = &kit_action_words[index];
        findlist_action *action = &kit_actions[index];
        *action = (findlist_action){.name = core_str_from_cstr(words->name), .title = core_str_from_cstr(words->title)};
        action->words = core_str_from_cstr(words->words);
        action->keys = core_str_from_cstr(words->keys);
        action->arguments = core_str_from_cstr(words->arguments);
        action->page = core_str_from_cstr(words->page);
        action->right = words->right;
        action->can_be_undone = words->can_be_undone;
    }
}

core_str_t findlist_kit_text(const char *text) { return core_str_from_cstr(text); }

bool findlist_kit_is(core_str_t text, const char *wanted) { return core_str_eq(text, core_str_from_cstr(wanted)); }

findlist_answer findlist_kit_may(const void *person, const findlist_action *action) {
    const findlist_kit_person *asker = person;
    findlist_answer answer = {.right = FINDLIST_YES};
    if ((asker->later & action->right) != 0) answer = (findlist_answer){.reason = core_str_from_cstr(asker->reason), .right = FINDLIST_NOT_NOW};
    if ((asker->rights & action->right) == 0) answer = (findlist_answer){.reason = core_str_from_cstr("secret"), .right = FINDLIST_NO};
    return answer;
}

findlist_lists findlist_kit_actions(const findlist_action *actions, size_t count) {
    return (findlist_lists){.actions = actions, .action_count = count, .may = findlist_kit_may, .person = &findlist_kit_lead};
}

findlist_lists findlist_kit_lists(const findlist_kit_person *person) {
    kit_fill_actions();
    findlist_lists lists = findlist_kit_actions(kit_actions, FINDLIST_KIT_ACTIONS);
    lists.screens = kit_places(kit_screen_words, kit_screens, FINDLIST_KIT_SCREENS);
    lists.panels = kit_places(kit_panel_words, kit_panels, FINDLIST_KIT_PANELS);
    lists.person = person;
    return lists;
}

findlist_places findlist_kit_hits(void) { return kit_places(kit_found_words, kit_found, FINDLIST_KIT_FOUND); }

bool findlist_kit_find(const findlist_lists *lists, const char *typed) {
    return findlist_find(lists, core_str_from_cstr(typed), &findlist_kit_room, &findlist_kit_rows);
}

const char *findlist_kit_titles(uint32_t most) {
    core_buf_t line;
    if (!core_buf_init(&line, kit_line, sizeof kit_line)) return "no room";
    for (uint32_t index = 0; index < findlist_kit_rows.count && index < most; index++) {
        core_buf_put_str(&line, core_str_from_cstr(index == 0 ? "" : ", "));
        core_buf_put_str(&line, findlist_kit_rows.rows[index].title);
    }
    return core_buf_cstr(&line);
}

const char *findlist_kit_key(uint32_t index) {
    core_buf_t key;
    if (!core_buf_init(&key, kit_line, sizeof kit_line)) return "no room";
    findlist_key(&findlist_kit_rows.rows[index], &key);
    return core_buf_cstr(&key);
}

findlist_choice findlist_kit_choose(const findlist_lists *lists, const char *key) { return findlist_choose(lists, core_str_from_cstr(key)); }
