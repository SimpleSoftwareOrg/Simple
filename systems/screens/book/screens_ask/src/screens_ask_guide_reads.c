#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

static const char *argument_words(uint8_t kind) {
    static const char *const words[] = {[SCREENDOC_ARGUMENT_NUMBER] = "number ", [SCREENDOC_ARGUMENT_NIGHT] = "a night such as 2026-12-31",
                                        [SCREENDOC_ARGUMENT_RANGE] = "week, month or last_month", [SCREENDOC_ARGUMENT_MONTH] = "a month such as 2026-12",
                                        [SCREENDOC_ARGUMENT_CHOICE] = "one of ", [SCREENDOC_ARGUMENT_PICK] = "an id",
                                        [SCREENDOC_ARGUMENT_WORDS] = "a text", [SCREENDOC_ARGUMENT_PLACE] = "only from the address"};
    return kind < sizeof words / sizeof words[0] ? words[kind] : "a value";
}

static void put_argument(const screens_ask_run *run, const screendoc_argument *argument) {
    screens_ask_say(run, argument->name);
    screens_ask_say(run, " (");
    screens_ask_say(run, argument_words(argument->kind));
    if (argument->kind == SCREENDOC_ARGUMENT_NUMBER && argument->least >= 0 && argument->most >= 0) {
        screens_ask_number(run, (uint32_t)argument->least);
        screens_ask_say(run, " to ");
        screens_ask_number(run, (uint32_t)argument->most);
    }
    for (uint32_t choice = 0; choice < argument->choice_count; choice++) {
        if (choice != 0) screens_ask_say(run, ", ");
        screens_ask_say(run, argument->choices[choice]);
    }
    screens_ask_say(run, ")");
}

static void put_arguments(const screens_ask_run *run, const screendoc_read *read) {
    if (read->argument_count == 0) return;
    screens_ask_say(run, " | arguments: ");
    for (uint32_t index = 0; index < read->argument_count; index++) {
        if (index != 0) screens_ask_say(run, ", ");
        put_argument(run, &read->arguments[index]);
    }
}

void screens_ask_guide_reads(const screens_ask_run *run) {
    const screendoc_rules *rules = screens_of_the_club.rules;
    screens_ask_say(run, "The reads a block can show. For the facts of one: guide with read and its name.");
    for (uint32_t index = 0; index < rules->read_count; index++) {
        screens_ask_say(run, "\n");
        screens_ask_say(run, rules->reads[index].name);
        put_arguments(run, &rules->reads[index]);
    }
    screens_ask_say(run, "\nValues of an address or a setting that an argument can take with {\"param\":\"...\"}:");
    for (uint32_t index = 0; index < rules->parameter_count; index++) {
        screens_ask_say(run, " ");
        screens_ask_say(run, rules->parameters[index].name);
    }
}

static const char *column_words(uint8_t kind) {
    static const char *const words[] = {[ROWS_COLUMN_WORDS] = "text", [ROWS_COLUMN_IDENTITY] = "id, never shown", [ROWS_COLUMN_PICTURE] = "picture",
                                        [ROWS_COLUMN_SWITCH] = "true or false", [ROWS_COLUMN_NUMBER] = "number", [ROWS_COLUMN_MONEY] = "money",
                                        [ROWS_COLUMN_DAY] = "day", [ROWS_COLUMN_MOMENT] = "moment", [ROWS_COLUMN_CLOCK] = "time",
                                        [ROWS_COLUMN_STATE] = "state", [ROWS_COLUMN_LINK] = "link for a button"};
    return kind != 0 && kind < sizeof words / sizeof words[0] ? words[kind] : "value";
}

static void put_column(const screens_ask_run *run, const rows_field *column) {
    screens_ask_say(run, "\n- ");
    screens_ask_say(run, column->name);
    screens_ask_say(run, ": ");
    screens_ask_say(run, column_words(column->kind));
    if (column->field != ROWS_FIELD_NONE) screens_ask_say(run, ", field");
    if (column->states != NULL) {
        screens_ask_say(run, " (");
        screens_ask_say(run, column->states);
        screens_ask_say(run, ")");
    }
    const char *means = column->fact != NULL ? column->fact : column->label;
    if (means == NULL) return;
    screens_ask_say(run, ". ");
    screens_ask_say(run, means);
}

static void put_columns(const screens_ask_run *run, const rows_table *table, uint16_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (table->columns[index].shape == shape) put_column(run, &table->columns[index]);
    }
}

static const char *list_of(const rows_table *table, uint16_t shape) {
    for (uint32_t index = 0; index < table->list_count; index++) {
        if (table->lists[index].shape == shape) return table->lists[index].name;
    }
    return "rows";
}

static void put_table(const screens_ask_run *run, const rows_table *table) {
    screens_ask_say(run, "\nIn each row:");
    put_columns(run, table, table->shape);
    for (uint32_t index = 0; index < table->list_count; index++) {
        screens_ask_say(run, "\nIn the list ");
        screens_ask_say(run, table->lists[index].name);
        screens_ask_say(run, ", inside ");
        screens_ask_say(run, list_of(table, table->lists[index].parent));
        screens_ask_say(run, ":");
        put_columns(run, table, table->lists[index].shape);
    }
}

void screens_ask_guide_read(screens_ask_run *run, core_str_t name) {
    const screendoc_rules *rules = screens_of_the_club.rules;
    for (uint32_t index = 0; index < rules->read_count; index++) {
        const screendoc_read *read = &rules->reads[index];
        if (!core_str_eq(name, core_str_from_cstr(read->name))) continue;
        screens_ask_put(run, name);
        put_arguments(run, read);
        put_table(run, read->table);
        return;
    }
    screens_ask_refuse(run, "Not found: there is no such read. See guide about reads.");
}

static void put_press(const screens_ask_run *run, const screendoc_press *press) {
    screens_ask_say(run, "\n- ");
    screens_ask_say(run, press->name);
    if (press->says != NULL) {
        screens_ask_say(run, ": ");
        screens_ask_say(run, press->says);
    }
    if (press->at_once != NULL) screens_ask_say(run, " | done at once, without a question; its words and its place come from the action");
    if (press->take_count == 0) return;
    screens_ask_say(run, " | takes from the row:");
    for (uint32_t index = 0; index < press->take_count; index++) {
        screens_ask_say(run, " ");
        screens_ask_say(run, press->takes[index]);
    }
}

void screens_ask_guide_actions(const screens_ask_run *run) {
    const screendoc_rules *rules = screens_of_the_club.rules;
    screens_ask_say(run, "A button is {\"id\":\"go\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"words\","
                         "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}}. Its action has one of these names:\n"
                         "- _go: opens a page. to is a column of the kind link, or a fixed link such as \"link:staff\".\n"
                         "- _back, _again, _next, _first: the way back, load again, the next rows, the first rows. Without context.\n"
                         "Fixed links:");
    for (uint32_t index = 0; index < rules->link_count; index++) {
        screens_ask_say(run, " ");
        screens_ask_say(run, rules->links[index]);
    }
    if (rules->press_count == 0) return;
    screens_ask_say(run, "\nWhat a press can do; the server asks the person first, with what will change, unless it is done at once:");
    for (uint32_t index = 0; index < rules->press_count; index++) put_press(run, &rules->presses[index]);
}
