#include "lib/view/shell/src/shell_internal.h"

enum { ACT_NAME, ACT_NEW, ACT_COPY, ACT_CLOSE };

enum { OPEN_NUMBER_AT = sizeof "screen open " - 1 };

typedef struct data_act {
    const char *change;
    const char *words;
} data_act;

static void data_pair(shell_pen *pen, const char *key, core_str_t words, size_t most) {
    core_buf_t clean;
    if (!core_buf_init(&clean, pen->page->sheet->clean, SHELL_LINE_BYTES)) return;
    shell_put_clean(&clean, words, most);
    json_w_key(&pen->writer, shell_str(key));
    json_w_string(&pen->writer, core_buf_str(&clean));
}

static void data_words(shell_pen *pen, const char *path, core_str_t words, size_t most) {
    core_buf_t clean;
    json_writer_t *writer = shell_open_json(pen);
    if (!core_buf_init(&clean, pen->page->sheet->clean, SHELL_LINE_BYTES)) return;
    shell_put_clean(&clean, words, most);
    json_w_string(writer, core_buf_str(&clean));
    shell_set_data(pen, path);
}

static void data_row(shell_pen *pen, core_str_t words) {
    json_writer_t *writer = &pen->writer;
    json_w_begin_array(writer);
    if (words.len > 0) {
        json_w_begin_object(writer);
        data_pair(pen, "words", words, SHELL_WORDS_MAX);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
}

static void data_line(shell_pen *pen, const char *path, core_str_t words) {
    (void)shell_open_json(pen);
    data_row(pen, words);
    shell_set_data(pen, path);
}

static void data_alarm(shell_pen *pen) {
    const shell_page *page = pen->page;
    core_buf_t words;
    json_writer_t *writer = shell_open_json(pen);
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    shell_put_clean(&words, page->alarm, SHELL_WORDS_MAX);
    if (page->since.len > 0) core_buf_put_str(&words, shell_str(", since "));
    shell_put_clean(&words, page->since, SHELL_LABEL_MAX);
    json_w_begin_array(writer);
    if (page->alarm.len > 0) {
        json_w_begin_object(writer);
        data_pair(pen, "words", core_buf_str(&words), SHELL_LINE_BYTES);
        json_w_key(writer, shell_str("stop"));
        data_row(pen, page->stop);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
    shell_set_data(pen, "/shell/alarm");
}

static void data_screens(shell_pen *pen, const char *path, uint32_t first, uint32_t end) {
    json_writer_t *writer = shell_open_json(pen);
    json_w_begin_array(writer);
    for (uint32_t index = first; index < end; index++) {
        char change[] = "screen open 1";
        change[OPEN_NUMBER_AT] = "12345678"[index];
        json_w_begin_object(writer);
        data_pair(pen, "words", shell_str(pen->page->screens->rows[index].name), SHELL_NAME_MAX);
        data_pair(pen, "change", shell_str(change), sizeof change);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
    shell_set_data(pen, path);
}

static void data_acts(shell_pen *pen) {
    static const data_act acts[] = {
        [ACT_NAME] = {"screen name", "Change the name"},
        [ACT_NEW] = {"screen new", "New screen"},
        [ACT_COPY] = {"screen copy", "Copy this screen"},
        [ACT_CLOSE] = {"screen close", "Close this screen"}};
    uint32_t count = pen->page->screens->count;
    json_writer_t *writer = shell_open_json(pen);
    json_w_begin_array(writer);
    for (size_t index = 0; index < sizeof acts / sizeof *acts; index++) {
        bool adds = index == ACT_NEW || index == ACT_COPY;
        if ((adds && count == SHELL_SCREENS_MAX) || (index == ACT_CLOSE && count == 1)) continue;
        json_w_begin_object(writer);
        data_pair(pen, "words", shell_str(acts[index].words), SHELL_LABEL_MAX);
        data_pair(pen, "change", shell_str(acts[index].change), SHELL_LABEL_MAX);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
    shell_set_data(pen, "/shell/acts");
}

static void data_figures(shell_pen *pen) {
    json_writer_t *writer = shell_open_json(pen);
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < pen->page->figure_count; index++) {
        json_w_begin_object(writer);
        data_pair(pen, "words", pen->page->figures[index].words, SHELL_LABEL_MAX);
        data_pair(pen, "name", shell_str(pen->page->figures[index].name), SHELL_KEY_MAX);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
    shell_set_data(pen, "/shell/figures");
}

static void data_head(shell_pen *pen) {
    const shell_screens *screens = pen->page->screens;
    core_str_t name = shell_str(screens->rows[screens->open].name);
    core_buf_t words;
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    core_buf_put_str(&words, name);
    core_buf_put_str(&words, shell_str(", the open screen"));
    data_screens(pen, "/shell/before", 0, screens->open);
    data_screens(pen, "/shell/after", screens->open + 1, screens->count);
    data_words(pen, "/shell/open", name, SHELL_NAME_MAX);
    data_words(pen, "/shell/name", name, SHELL_NAME_MAX);
    data_words(pen, "/shell/spoken", core_buf_str(&words), SHELL_WORDS_MAX);
    data_acts(pen);
    if (pen->fault == A2UI_VIEW_OK) pen->fault = a2ui_view_set_data_json(pen->out, pen->scratch, shell_str("/shell/arranging"), shell_str("false"));
}

static void data_words_well(shell_pen *pen) {
    core_buf_t words;
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    shell_sentence(pen->page, &words);
    data_words(pen, "/shell/well", core_buf_str(&words), SHELL_WORDS_MAX);
}

static void data_words_more(shell_pen *pen) {
    core_buf_t words;
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    shell_more_words(pen->page, &words);
    data_words(pen, "/shell/more", core_buf_str(&words), SHELL_WORDS_MAX);
}

static void data_said(shell_pen *pen) {
    core_buf_t words;
    if (!core_buf_init(&words, pen->page->sheet->words, SHELL_LINE_BYTES)) return;
    shell_said_words(pen->page, &words);
    data_line(pen, "/shell/said", core_buf_str(&words));
}

void shell_draw_data(shell_pen *pen) {
    const shell_page *page = pen->page;
    bool look = page->screens->rows[page->screens->open].look;
    data_alarm(pen);
    data_head(pen);
    data_words(pen, "/shell/main", page->main, SHELL_LABEL_MAX);
    data_line(pen, "/shell/news", page->news);
    data_line(pen, "/shell/look", shell_str(look ? "The standard has changed: look" : ""));
    data_said(pen);
    data_words_well(pen);
    data_figures(pen);
    data_line(pen, "/shell/stop", page->stop);
    if (page->phone) data_words_more(pen);
}
