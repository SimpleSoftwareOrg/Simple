#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/posting_system.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "tools/postshadow/src/postshadow_internal.h"

enum { POSTSHADOW_VENUE_STEP_BYTES = 65536, POSTSHADOW_VENUE_INBOX_BYTES = 32768, POSTSHADOW_VENUE_INBOX_INPUTS = 8 };

static const ev_subsystem postshadow_venue_subsystems[] = {
    {.name = "calendar", .catalog = &calendar_catalog, .instances = NULL, .instance_count = 0},
    {.name = "people", .catalog = &people_catalog, .instances = NULL, .instance_count = 0},
};

static const ev_kind_ref postshadow_venue_inputs[] = {
    {CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {CALENDAR_EVENT_CONTENT_SET, &calendar_event_content_set_entry},
    {CALENDAR_EVENT_TICKETS_SET, &calendar_event_tickets_set_entry},
    {CALENDAR_EVENT_IMAGES_SET, &calendar_event_images_set_entry},
    {PEOPLE_ADDED, &people_added_entry},
    {PEOPLE_EMAIL_SET, &people_email_set_entry},
    {PEOPLE_REMOVED, &people_removed_entry},
    {PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static const ev_system postshadow_venue_stub = {
    .name = "venue",
    .subsystems = postshadow_venue_subsystems,
    .subsystem_count = 2,
    .inputs = postshadow_venue_inputs,
    .input_count = sizeof postshadow_venue_inputs / sizeof postshadow_venue_inputs[0],
    .step_bytes = POSTSHADOW_VENUE_STEP_BYTES,
    .inbox_bytes = POSTSHADOW_VENUE_INBOX_BYTES,
    .inbox_inputs = POSTSHADOW_VENUE_INBOX_INPUTS,
};

static void postshadow_front_noop(const ev_view *view, const ev_head *head,
                                  const unsigned char *payload, ev_out *out) {
    (void)view; (void)head; (void)payload; (void)out;
}

static const ev_entry *const postshadow_front_entries[] = {
    &call_request_7_entry, &endpoints_verdict_entry, &call_reply_entry, &declare_row_entry};
static const ev_catalog *const postshadow_front_libs[] = {&call_library, &endpoints_library, &declare_library};
static const ev_catalog postshadow_front_catalog = {
    .name = "frontstub.mcp", .scope = 1, .entries = postshadow_front_entries, .entry_count = 4,
    .libraries = postshadow_front_libs, .library_count = 3};
static const ev_emit postshadow_front_emits[] = {
    {.kind = 4096, .most = 1, .entry = &call_request_7_entry},
    {.kind = 4097, .most = 1, .entry = &endpoints_verdict_entry}};
static const ev_handler postshadow_front_handlers[] = {
    {.kind = 4098, .least = sizeof(call_reply), .entry = &call_reply_entry, .handle = postshadow_front_noop},
    {.kind = 4099, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = postshadow_front_noop},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = postshadow_front_noop, .emits = postshadow_front_emits, .emit_count = 2}};
static const ev_module postshadow_front_mod = {
    .name = "mcp.standin", .handlers = postshadow_front_handlers, .handler_count = 3};
static const ev_instance postshadow_front_inst[] = {{.module = &postshadow_front_mod}};
static const ev_subsystem postshadow_front_sub[] = {
    {.name = "mcp", .catalog = &postshadow_front_catalog, .instances = postshadow_front_inst, .instance_count = 1}};
static const ev_system postshadow_front_stub = {
    .name = "frontstub", .subsystems = postshadow_front_sub, .subsystem_count = 1,
    .step_bytes = 262144, .inbox_bytes = 0, .inbox_inputs = 0};

static const ev_subsystem postshadow_inbox_subsystems[] = {
    {.name = "mail", .catalog = &mail_catalog, .instances = NULL, .instance_count = 0},
};

static const ev_kind_ref postshadow_inbox_inputs[] = {
    {MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry},
};

static const ev_system postshadow_inbox_stub = {
    .name = "inbox",
    .subsystems = postshadow_inbox_subsystems,
    .subsystem_count = 1,
    .inputs = postshadow_inbox_inputs,
    .input_count = 1,
    .step_bytes = POSTSHADOW_VENUE_STEP_BYTES,
    .inbox_bytes = POSTSHADOW_VENUE_INBOX_BYTES,
    .inbox_inputs = 1,
};

static const ev_route postshadow_routes[] = {
    {1, CALENDAR_EVENT_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry, false},
    {1, CALENDAR_EVENT_NAMED, 0, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry, false},
    {1, CALENDAR_EVENT_SLUGGED, 0, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry, false},
    {1, CALENDAR_EVENT_REMOVED, 0, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry, false},
    {1, CALENDAR_EVENT_CONTENT_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
     &calendar_event_content_set_entry, false},
    {1, CALENDAR_EVENT_TICKETS_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
     &calendar_event_tickets_set_entry, false},
    {1, CALENDAR_EVENT_IMAGES_SET, 0, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
     &calendar_event_images_set_entry, false},
    {2, 4096, 0, POSTING_FOREIGN_CALL_REQUEST_7, &call_request_7_entry, false},
    {2, 4097, 0, POSTING_FOREIGN_ENDPOINTS_VERDICT, &endpoints_verdict_entry, false},
    {0, EDITORIAL_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, EDITORIAL_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, CHANNELS_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, CHANNELS_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {0, ASSIST_CALL_REPLY, 2, 4098, &call_reply_entry, false},
    {0, ASSIST_DECLARE_ROW, 2, 4099, &declare_row_entry, false},
    {1, PEOPLE_ADDED, 0, POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry, false},
    {1, PEOPLE_EMAIL_SET, 0, POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry, false},
    {1, PEOPLE_REMOVED, 0, POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry, false},
    {1, PEOPLE_OWNERS_SEEDED, 0, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry, false},
    {3, MAIL_WAITING_FOR_POSTING, 0, POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry, false},
};

static const ev_system *const postshadow_systems[POSTSHADOW_SYSTEM_COUNT] = {
    &posting_system, &postshadow_venue_stub, &postshadow_front_stub, &postshadow_inbox_stub};

static const ev_application postshadow_app = {
    .name = "posting",
    .systems = postshadow_systems,
    .system_count = POSTSHADOW_SYSTEM_COUNT,
    .routes = postshadow_routes,
    .route_count = sizeof postshadow_routes / sizeof postshadow_routes[0],
};

const ev_application *postshadow_application(void) {
    return &postshadow_app;
}

void postshadow_default_options(postshadow_options *options) {
    if (options == NULL) return;
    memset(options, 0, sizeof *options);
    options->tolerance_s = POSTSHADOW_DEFAULT_TOLERANCE_S;
    options->text.ignore_trailing_space = true;
    options->text.ignore_trailing_empty = true;
    options->text.ignore_crlf = true;
}

static bool parse_u64_strict(const char *text, uint64_t *out) {
    uint64_t total = 0;
    size_t index = 0;
    if (text == NULL || text[0] == '\0') return false;
    while (text[index] != '\0') {
        uint8_t digit = postshadow_digit_value((unsigned char)text[index]);
        if (digit == 255) return false;
        if (total > (UINT64_MAX - digit) / 10u) return false;
        total = total * 10u + digit;
        index += 1;
    }
    *out = total;
    return true;
}

static bool handle_ignore_flag(const char *arg, postshadow_options *options) {
    if (strcmp(arg, "--no-ignore-trailing-space") == 0) {
        options->text.ignore_trailing_space = false;
        return true;
    }
    if (strcmp(arg, "--no-ignore-trailing-empty") == 0) {
        options->text.ignore_trailing_empty = false;
        return true;
    }
    if (strcmp(arg, "--no-ignore-crlf") == 0) {
        options->text.ignore_crlf = false;
        return true;
    }
    return false;
}

static bool handle_flag_option(const char *arg, postshadow_options *options) {
    if (strcmp(arg, "--show-text") == 0) {
        options->show_text = true;
        return true;
    }
    if (strcmp(arg, "--counts-only") == 0) {
        options->counts_only = true;
        return true;
    }
    return handle_ignore_flag(arg, options);
}

static bool parse_value_option(const char *arg, const char *value, postshadow_options *options,
                               postshadow_sink error_sink) {
    if (strcmp(arg, "--tolerance") == 0) {
        if (!parse_u64_strict(value, &options->tolerance_s)) {
            (void)postshadow_emit_cstr(error_sink, "invalid option or value");
            return false;
        }
        return true;
    }
    if (strcmp(arg, "--as") == 0) {
        return postshadow_parse_channel_map_arg(value, &options->channel_map, error_sink);
    }
    if (strcmp(arg, "--week") == 0) {
        if (!postshadow_parse_week_arg(value, &options->filter_week_day, error_sink)) return false;
        options->has_filter_week = true;
        return true;
    }
    return false;
}

static bool is_value_option(const char *arg) {
    if (strcmp(arg, "--tolerance") == 0) return true;
    if (strcmp(arg, "--as") == 0) return true;
    return strcmp(arg, "--week") == 0;
}

static bool record_positional(const char *arg, postshadow_cli_args *parsed, int *pos_count) {
    if (*pos_count == 0) {
        parsed->log_path = arg;
    } else if (*pos_count == 1) {
        parsed->export_path = arg;
    } else {
        return false;
    }
    *pos_count += 1;
    return true;
}

static bool finish_cli_args(postshadow_cli_args *parsed, int pos_count, postshadow_sink error_sink) {
    if (pos_count != 2 || parsed->log_path == NULL || parsed->export_path == NULL) {
        (void)postshadow_emit_cstr(error_sink, "usage: postshadow [options] <log-file> <export-file>");
        return false;
    }
    if (parsed->options.show_text && parsed->options.counts_only) {
        (void)postshadow_emit_cstr(error_sink, "--show-text and --counts-only cannot be used together");
        return false;
    }
    return true;
}

typedef struct arg_cursor {
    int count;
    int index;
    int pos_count;
    bool end_opts;
    char **arguments;
    postshadow_cli_args *parsed;
    postshadow_sink error_sink;
} arg_cursor;

static bool postshadow_parse_long_opt(arg_cursor *cursor, const char *arg) {
    if (is_value_option(arg)) {
        if (cursor->index + 1 >= cursor->count) {
            (void)postshadow_emit_cstr(cursor->error_sink, "invalid option or value");
            return false;
        }
        if (!parse_value_option(arg, cursor->arguments[cursor->index + 1], &cursor->parsed->options,
                                cursor->error_sink)) return false;
        cursor->index += 2;
        return true;
    }
    if (handle_flag_option(arg, &cursor->parsed->options)) {
        cursor->index += 1;
        return true;
    }
    (void)postshadow_emit_cstr(cursor->error_sink, "invalid option or value");
    return false;
}

static bool parse_one_arg(arg_cursor *cursor) {
    const char *arg = cursor->arguments[cursor->index];
    if (!cursor->end_opts && strcmp(arg, "--") == 0) {
        cursor->end_opts = true;
        cursor->index += 1;
        return true;
    }
    if (!cursor->end_opts && arg[0] == '-' && arg[1] == '-') {
        return postshadow_parse_long_opt(cursor, arg);
    }
    if (record_positional(arg, cursor->parsed, &cursor->pos_count)) {
        cursor->index += 1;
        return true;
    }
    (void)postshadow_emit_cstr(cursor->error_sink, "too many positional arguments");
    return false;
}

bool postshadow_parse_args(int32_t count, char **arguments, postshadow_cli_args *parsed, postshadow_sink error_sink) {
    arg_cursor cursor = {count, 1, 0, false, arguments, parsed, error_sink};
    if (parsed == NULL || (count > 0 && arguments == NULL)) return false;
    memset(parsed, 0, sizeof *parsed);
    postshadow_default_options(&parsed->options);
    while (cursor.index < cursor.count) {
        if (!parse_one_arg(&cursor)) return false;
    }
    return finish_cli_args(parsed, cursor.pos_count, error_sink);
}

static evreplay_config postshadow_house_config(postshadow_log_source log_source, postshadow_work *work) {
    evreplay_config config = *log_source.house;
    config.files = log_source.files;
    config.file_name = log_source.file_name;
    config.guard = &work->guard;
    config.fold_only = true;
    return config;
}

static evreplay_config build_replay_config(postshadow_log_source log_source, postshadow_work *work) {
    evplan_tables tables = {work->kinds, POSTSHADOW_KINDS_CAP, work->refs, POSTSHADOW_REFS_CAP,
                            work->instances, POSTSHADOW_INSTANCES_CAP};
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = &postshadow_app;
    config.files = log_source.files;
    config.file_name = log_source.file_name;
    config.guard = &work->guard;
    config.tables = tables;
    config.memory = work->memory;
    config.memory_bytes = sizeof work->memory;
    config.scratch = work->scratch;
    config.scratch_bytes = sizeof work->scratch;
    config.group_bytes = POSTSHADOW_GROUP_BYTES;
    config.window_bytes = POSTSHADOW_WINDOW_BYTES;
    config.fold_only = true;
    return config;
}

static uint16_t postshadow_posting_index(const ev_application *application) {
    for (uint16_t index = 0; index < application->system_count; index++) {
        if (strcmp(application->systems[index]->name, posting_system.name) == 0) return index;
    }
    return EVPLAN_NONE;
}

static const void *find_selector(const evreplay *replay, uint16_t system, const char *name, uint32_t expected_bytes) {
    uint16_t index = system == EVPLAN_NONE ? EVPLAN_NONE : evreplay_selector(replay, system, name);
    uint32_t found = 0;
    const void *state;
    if (index == EVPLAN_NONE) return NULL;
    state = evreplay_state(replay, system, index, &found);
    if (state == NULL || found != expected_bytes) return NULL;
    return state;
}

static bool replay_posting_log(postshadow_log_source log_source, postshadow_work *work, postshadow_sink err_sink) {
    const evreplay_config config = log_source.house != NULL ? postshadow_house_config(log_source, work)
                                                            : build_replay_config(log_source, work);
    evreplay_report replay_report;
    evreplay_rc result;
    work->guard.poisoned = false;
    work->posting_index = postshadow_posting_index(config.application);
    result = evreplay_run(&work->replay, &config, &replay_report);
    if (result == EVREPLAY_SAME && replay_report.skipped == 0) return true;
    (void)postshadow_emit_cstr(err_sink, "failed to replay event log");
    if (result == EVREPLAY_CATALOG || result == EVREPLAY_SYSTEMS || replay_report.skipped != 0) {
        (void)postshadow_emit_cstr(err_sink, "it was written by another build: use the postshadow of the build that runs on the server");
    }
    return false;
}

static postshadow_status postshadow_compare_replayed(const postshadow_run_args *args, postshadow_work *work) {
    const posts_state *posts = find_selector(&work->replay, (uint16_t)work->posting_index, "editorial.posts", sizeof(posts_state));
    const schedule_state *sched = find_selector(&work->replay, (uint16_t)work->posting_index, "editorial.schedule", sizeof(schedule_state));
    const rules_state *rules = find_selector(&work->replay, (uint16_t)work->posting_index, "editorial.rules", sizeof(rules_state));
    posting_zone_setting zone = postshadow_zone_from_rules(rules);
    postshadow_log_view log_view = {posts, sched, &zone};
    postshadow_print_ctx print_ctx;
    if (posts == NULL || sched == NULL) {
        (void)postshadow_emit_cstr(args->err_sink, "posting selectors missing from replay");
        return POSTSHADOW_ERR_LOG;
    }
    if (rules == NULL || rules->zone_set == 0) {
        (void)postshadow_emit_cstr(args->err_sink, "the log holds no time zone of the venue, so no week and no hour can be told: nothing was compared");
        return POSTSHADOW_ERR_NO_ZONE;
    }
    postshadow_compare_view(&log_view, args->options, work);
    print_ctx = (postshadow_print_ctx){&work->report, posts, work, args->options, args->out_sink};
    if (!postshadow_print_report(&print_ctx)) return POSTSHADOW_ERR_OUTPUT;
    return postshadow_status_of(&work->report);
}

postshadow_status postshadow_run_memory(const postshadow_run_args *args, postshadow_work *work) {
    if (args == NULL || args->options == NULL || work == NULL) return POSTSHADOW_ERR_USAGE;
    if (!postshadow_export_parse(&work->exported, args->export_data, args->export_size, args->err_sink)) {
        return POSTSHADOW_ERR_EXPORT;
    }
    if (!replay_posting_log(args->log_source, work, args->err_sink)) return POSTSHADOW_ERR_LOG;
    return postshadow_compare_replayed(args, work);
}
