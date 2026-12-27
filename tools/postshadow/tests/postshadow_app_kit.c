#include <stdio.h>
#include <string.h>

#include "tools/postshadow/postshadow_house.h"
#include "tools/postshadow/tests/postshadow_app_kit.h"

enum {
    APP_RECORD_BYTES = 8192,
    APP_TEXT_BYTES = 4096,
    APP_DAY_S = 86400,
    APP_HOUR_S = 3600,
    APP_MINUTE_S = 60,
    APP_FIRST_DAY_UTC = 1798761600,
    APP_OUT_BYTES = 8192,
    APP_ERR_BYTES = 2048
};

typedef struct app_capture {
    char data[APP_OUT_BYTES];
    size_t cap;
    size_t used;
} app_capture;

static postshadow_work app_work;
static char app_record[APP_RECORD_BYTES];
static char app_text[APP_TEXT_BYTES];
static app_capture app_stdout;
static app_capture app_stderr;
static evreplay_config app_house;

static bool app_capture_line(void *context, core_str_t line) {
    app_capture *target = context;
    if (line.len + 2u > target->cap - target->used) {
        return false;
    }
    if (line.len > 0u) {
        memcpy(target->data + target->used, line.ptr, line.len);
    }
    target->used += line.len;
    target->data[target->used] = '\n';
    target->used += 1u;
    target->data[target->used] = '\0';
    return true;
}

static void app_capture_reset(app_capture *target, size_t cap) {
    target->cap = cap;
    target->used = 0u;
    target->data[0] = '\0';
}

static bool app_apply_query_options(const postshadow_app_query *query, postshadow_options *options) {
    postshadow_sink err_sink = {&app_stderr, app_capture_line};
    postshadow_default_options(options);
    if (query->has_tolerance) {
        options->tolerance_s = query->tolerance_s;
    }
    options->show_text = query->show_text;
    if (query->week != NULL) {
        if (!postshadow_parse_week_arg(query->week, &options->filter_week_day, err_sink)) {
            return false;
        }
        options->has_filter_week = true;
    }
    if (query->channel_map != NULL) {
        return postshadow_parse_channel_map_arg(query->channel_map, &options->channel_map, err_sink);
    }
    return true;
}

static bool app_say(void *context, core_str_t line) {
    (void)context;
    (void)fprintf(stderr, "postshadow: %.*s\n", (int)line.len, line.ptr);
    return true;
}

static void app_hex(const uint8_t event_id[EDITORIAL_ID_BYTES], char out[EDITORIAL_ID_BYTES * 2 + 1]) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(out + index * 2u, 3u, "%02x", (unsigned)event_id[index]);
    }
}

static bool app_escape(core_str_t text) {
    size_t used = 0;
    for (size_t index = 0; index < text.len; index++) {
        if (used + 3u > sizeof app_text || text.ptr[index] == '\\') return false;
        if (text.ptr[index] == '\n') app_text[used++] = '\\';
        app_text[used++] = text.ptr[index];
        if (text.ptr[index] == '\n') app_text[used - 1u] = 'n';
    }
    app_text[used] = '\0';
    return used > 0u;
}

static size_t app_put_record(const postshadow_app_sent *sent) {
    char event_hex[EDITORIAL_ID_BYTES * 2 + 1];
    const int64_t since = sent->published_utc - APP_FIRST_DAY_UTC;
    const int64_t left = since % APP_DAY_S;
    int written;
    if (since < 0 || since >= (int64_t)31 * APP_DAY_S || !app_escape(sent->text)) return 0u;
    app_hex(sent->event_id, event_hex);
    written = snprintf(app_record, sizeof app_record, "telegram\t%s\t2027-01-%02dT%02d:%02d:%02dZ\ten\t%s\t\n", event_hex,
                       (int)(since / APP_DAY_S) + 1, (int)(left / APP_HOUR_S), (int)(left % APP_HOUR_S / APP_MINUTE_S),
                       (int)(left % APP_MINUTE_S), app_text);
    return written <= 0 || (size_t)written >= sizeof app_record ? 0u : (size_t)written;
}

const postshadow_channel_counts *postshadow_app_compare(ports_kfs_t files, const postshadow_app_sent *sent, int *exit_code) {
    static evreplay_config house;
    postshadow_options options;
    postshadow_run_args args = {.export_data = (const unsigned char *)app_record, .export_size = app_put_record(sent),
                                .options = &options, .out_sink = {NULL, app_say}, .err_sink = {NULL, app_say}};
    postshadow_default_options(&options);
    house = postshadow_house();
    args.log_source = (postshadow_log_source){.files = files, .file_name = core_str_from_cstr("events.raw"), .house = &house};
    *exit_code = postshadow_exit_of(postshadow_run_memory(&args, &app_work));
    return &app_work.report.total;
}

postshadow_app_reply postshadow_app_run(ports_kfs_t files, const postshadow_app_query *query) {
    postshadow_options options;
    postshadow_run_args args;
    postshadow_status status;
    app_capture_reset(&app_stdout, APP_OUT_BYTES);
    app_capture_reset(&app_stderr, APP_ERR_BYTES);
    if (!app_apply_query_options(query, &options)) {
        return (postshadow_app_reply){&app_work.report, app_stdout.data, app_stderr.data, POSTSHADOW_EXIT_BAD_INPUT, {0}};
    }
    app_house = postshadow_house();
    args = (postshadow_run_args){
        .log_source = {.files = files, .file_name = core_str_from_cstr("events.raw"), .house = &app_house},
        .export_data = query->export_data,
        .export_size = query->export_size,
        .options = &options,
        .out_sink = {&app_stdout, app_capture_line},
        .err_sink = {&app_stderr, app_capture_line}};
    status = postshadow_run_memory(&args, &app_work);
    return (postshadow_app_reply){&app_work.report, app_stdout.data, app_stderr.data, postshadow_exit_of(status), {0}};
}
