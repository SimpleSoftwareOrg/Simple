#include "tools/lake/command/read/command_read.h"

#include <string.h>

#include "tools/lake/command/read/src/command_text.h"

typedef enum { LINE_TYPE = 0, LINE_TIME, LINE_SESSION, LINE_AGENT } command_line_field;

typedef enum {
    WORD_END = 0, WORD_ASSISTANT, WORD_USER, WORD_QUEUE, WORD_MESSAGE, WORD_CONTENT, WORD_TYPE, WORD_CALL, WORD_ID, WORD_NAME, WORD_SHELL,
    WORD_STOP, WORD_INPUT, WORD_COMMAND, WORD_BACKGROUND, WORD_TASK, WORD_RESULT, WORD_RESULT_OF, WORD_ERROR, WORD_TEXT, WORD_OTHER
} command_word;

enum {
    SHARED_COLUMNS = 1 << COMMAND_ID | 1 << COMMAND_TIME | 1 << COMMAND_SESSION | 1 << COMMAND_AGENT,
    START_COLUMNS = SHARED_COLUMNS | 1 << COMMAND_BACKGROUND | 1 << COMMAND_KIND | 1 << COMMAND_DIGEST | 1 << COMMAND_SIZE,
    END_COLUMNS = SHARED_COLUMNS | 1 << COMMAND_DIGEST | 1 << COMMAND_SIZE | 1 << COMMAND_EXIT,
    NOTICE_COLUMNS = SHARED_COLUMNS | 1 << COMMAND_EXIT,
    TASK_COLUMNS = SHARED_COLUMNS | 1 << COMMAND_TASK
};

_Static_assert(COMMAND_TASK + 1 == COMMAND_COLUMNS, "an item has one value for each column");

static const char *const line_paths[COMMAND_LINE_FIELDS] = {"type", "timestamp", "sessionId", "agentId"};

static const char *const words[] = {
    "",     "assistant", "user",  "queue-operation", "message",           "content", "type",        "tool_use",    "id",       "name",
    "Bash", "TaskStop",  "input", "command",         "run_in_background", "task_id", "tool_result", "tool_use_id", "is_error", "text",
};

_Static_assert(sizeof words / sizeof words[0] == WORD_OTHER, "each word has its text");

static command_word word_of(core_str_t text) {
    uint32_t word = WORD_ASSISTANT;
    while (word < WORD_OTHER && !core_str_eq(text, core_str_from_cstr(words[word]))) word++;
    return (command_word)word;
}

static core_str_t string_of(const command_reading *reading) {
    const core_str_t none = {NULL, 0};
    return reading->token.kind == JP_STRING ? reading->token.text : none;
}

static command_word next_key(command_reading *reading) {
    command_word key;
    if (jpull_next(&reading->parser, &reading->token) != JP_KEY) return WORD_END;
    key = word_of(reading->token.text);
    (void)jpull_next(&reading->parser, &reading->token);
    return key;
}

static bool next_element(command_reading *reading) {
    const jpull_kind_t kind = jpull_next(&reading->parser, &reading->token);
    return kind != JP_END_ARR && kind != JP_ERROR && kind != JP_END;
}

static void skip(command_reading *reading) {
    int32_t depth = 0;
    jpull_kind_t kind = reading->token.kind;
    while (kind != JP_ERROR && kind != JP_END) {
        if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) depth++;
        if (kind == JP_END_OBJ || kind == JP_END_ARR) depth--;
        if (depth <= 0) return;
        kind = jpull_next(&reading->parser, &reading->token);
    }
}

static void take_command(command_reading *reading) {
    char *kind = reading->item.values[COMMAND_KIND];
    core_buf_t written;
    if (reading->token.kind != JP_STRING) return;
    command_letters_start(reading);
    command_letters_add(reading, &reading->token);
    command_letters_end(reading);
    if (reading->token.overlong || !core_buf_init(&written, kind, COMMAND_VALUE_BYTES)) return;
    if (!command_kind(&reading->scan, reading->pass, reading->token.text, &written)) memcpy(kind, "?", 2);
}

static char truth_of(jpull_kind_t kind) {
    if (kind == JP_TRUE) return '1';
    return kind == JP_FALSE ? '0' : '\0';
}

static void read_input(command_reading *reading) {
    command_word key = reading->token.kind == JP_BEGIN_OBJ ? next_key(reading) : WORD_END;
    for (; key != WORD_END; key = next_key(reading)) {
        if (key == WORD_COMMAND) take_command(reading);
        if (key == WORD_BACKGROUND) reading->item.values[COMMAND_BACKGROUND][0] = truth_of(reading->token.kind);
        if (key == WORD_TASK) command_id_take(string_of(reading), reading->item.values[COMMAND_TASK]);
        skip(reading);
    }
}

static void take_answer(command_reading *reading) {
    if (reading->token.kind != JP_STRING) reading->letters_lost = true;
    if (reading->token.kind == JP_STRING) command_letters_add(reading, &reading->token);
    command_opening_read(&reading->item, &reading->token);
}

static void read_part(command_reading *reading) {
    command_word key = reading->token.kind == JP_BEGIN_OBJ ? next_key(reading) : WORD_END;
    bool is_text = false;
    for (; key != WORD_END; key = next_key(reading)) {
        if (key == WORD_TYPE) is_text = word_of(string_of(reading)) == WORD_TEXT;
        if (key == WORD_TEXT) take_answer(reading);
        skip(reading);
    }
    reading->item.opened = true;
    if (!is_text) reading->letters_lost = true;
}

static void read_answer(command_reading *reading) {
    const bool parts = reading->token.kind == JP_BEGIN_ARR;
    command_letters_start(reading);
    if (!parts) take_answer(reading);
    while (parts && next_element(reading)) {
        read_part(reading);
        skip(reading);
    }
    command_letters_end(reading);
}

static void take_member(command_reading *reading, command_word key) {
    command_item *item = &reading->item;
    if (key == WORD_ID || key == WORD_RESULT_OF) command_id_take(string_of(reading), item->values[COMMAND_ID]);
    if (key == WORD_TYPE) item->type = word_of(string_of(reading));
    if (key == WORD_NAME) item->tool = word_of(string_of(reading));
    if (key == WORD_ERROR) item->failed = reading->token.kind == JP_TRUE;
    if (key == WORD_TEXT) command_notice_read(item, string_of(reading));
    if (key == WORD_INPUT) read_input(reading);
    if (key == WORD_CONTENT) read_answer(reading);
}

static void start_item(command_reading *reading) {
    char(*values)[COMMAND_VALUE_BYTES] = reading->item.values;
    int64_t time_ms = 0;
    core_buf_t written;
    memset(&reading->item, 0, sizeof reading->item);
    memcpy(values[COMMAND_BACKGROUND], "0", 2);
    memcpy(values[COMMAND_KIND], "?", 2);
    command_id_take(core_str_from_cstr(reading->fields[LINE_SESSION].text), values[COMMAND_SESSION]);
    command_id_take(core_str_from_cstr(reading->fields[LINE_AGENT].text), values[COMMAND_AGENT]);
    if (!usage_time_read(core_str_from_cstr(reading->fields[LINE_TIME].text), &time_ms) || time_ms < 0) return;
    if (core_buf_init(&written, values[COMMAND_TIME], COMMAND_VALUE_BYTES)) core_buf_put_u64(&written, (uint64_t)time_ms);
}

static void put_row(command_reading *reading, const char *phase, uint32_t columns) {
    const command_item *item = &reading->item;
    uint32_t column;
    if (item->values[COMMAND_ID][0] == '\0') return;
    if ((columns & 1u << COMMAND_DIGEST) != 0 && item->values[COMMAND_DIGEST][0] == '\0') reading->counts.without_digest++;
    core_buf_put_str(reading->rows, core_str_from_cstr(phase));
    for (column = COMMAND_ID; column < COMMAND_COLUMNS; column++) {
        core_buf_put_char(reading->rows, '\t');
        if ((columns >> column & 1u) != 0) core_buf_put_str(reading->rows, core_str_from_cstr(item->values[column]));
    }
    core_buf_put_char(reading->rows, '\n');
    reading->row_count++;
}

static void put_result(command_reading *reading) {
    const command_item *item = &reading->item;
    char *stated = reading->item.values[COMMAND_EXIT];
    if (!item->failed && item->values[COMMAND_TASK][0] != '\0') {
        put_row(reading, "moved", TASK_COLUMNS);
        return;
    }
    if (!item->failed) memcpy(stated, "0", 2);
    if (item->failed && stated[0] == '\0' && !item->opening_lost) memcpy(stated, "error", 6);
    put_row(reading, "end", END_COLUMNS);
}

static void put_call(command_reading *reading) {
    if (reading->item.type != WORD_CALL) return;
    if (reading->item.tool == WORD_SHELL) put_row(reading, "start", START_COLUMNS);
    if (reading->item.tool == WORD_STOP) put_row(reading, "stop", TASK_COLUMNS);
}

static void put_item(command_reading *reading) {
    const command_item *item = &reading->item;
    if (reading->line_type == WORD_ASSISTANT) {
        put_call(reading);
    } else if (item->type == WORD_TEXT && item->notice) {
        put_row(reading, "end", NOTICE_COLUMNS);
    } else if (item->type == WORD_RESULT && reading->line_type == WORD_USER) {
        put_result(reading);
    }
}

static void read_item(command_reading *reading) {
    command_word key = reading->token.kind == JP_BEGIN_OBJ ? next_key(reading) : WORD_END;
    start_item(reading);
    for (; key != WORD_END; key = next_key(reading)) {
        take_member(reading, key);
        skip(reading);
    }
    put_item(reading);
}

static void read_content(command_reading *reading) {
    if (reading->token.kind == JP_BEGIN_ARR) {
        while (next_element(reading)) {
            read_item(reading);
            skip(reading);
        }
        return;
    }
    start_item(reading);
    reading->item.type = WORD_TEXT;
    command_notice_read(&reading->item, string_of(reading));
    put_item(reading);
}

static bool find_key(command_reading *reading, command_word wanted) {
    command_word key = reading->token.kind == JP_BEGIN_OBJ ? next_key(reading) : WORD_END;
    for (; key != WORD_END && key != wanted; key = next_key(reading)) skip(reading);
    return key == wanted;
}

static void read_rows(command_reading *reading, core_str_t line) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = JPULL_DEPTH_CAP;
    limits.skip_overlong = true;
    reading->line_type = word_of(core_str_from_cstr(reading->fields[LINE_TYPE].text));
    if (reading->line_type == WORD_END || reading->line_type > WORD_QUEUE) return;
    if (!jpull_init(&reading->parser, reading->scratch, sizeof reading->scratch, &limits)) return;
    if (!jpull_feed(&reading->parser, line, true)) return;
    (void)jpull_next(&reading->parser, &reading->token);
    if (reading->line_type != WORD_QUEUE && !find_key(reading, WORD_MESSAGE)) return;
    if (find_key(reading, WORD_CONTENT)) read_content(reading);
}

void command_reading_start(command_reading *reading, const command_words *pass) {
    memset(reading, 0, sizeof *reading);
    reading->pass = pass;
}

uint32_t command_read(command_reading *reading, core_str_t line, core_buf_t *rows) {
    const usage_field_table table = {line_paths, reading->fields, COMMAND_LINE_FIELDS};
    const size_t before = core_buf_len(rows);
    const bool fits = line.len <= COMMAND_LINE_BYTES;
    reading->rows = rows;
    reading->row_count = 0;
    reading->counts.lines++;
    if (fits && usage_fields_read(&reading->work, line, &table)) {
        read_rows(reading, line);
    } else if (fits) {
        reading->counts.malformed++;
    }
    if (core_buf_overflow(rows)) {
        core_buf_truncate(rows, before);
        reading->row_count = 0;
    }
    if (!fits || core_buf_overflow(rows)) reading->counts.too_long++;
    reading->counts.rows += reading->row_count;
    return reading->row_count;
}
