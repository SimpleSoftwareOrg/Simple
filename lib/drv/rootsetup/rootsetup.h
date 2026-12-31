#ifndef LIB_DRV_ROOTSETUP_ROOTSETUP_H
#define LIB_DRV_ROOTSETUP_ROOTSETUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/exports/exports.h"
#include "lib/drv/hookserve/hookserve.h"
#include "lib/drv/https/https.h"
#include "lib/drv/keyserve/keyserve.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/media/media.h"
#include "lib/drv/mediaserve/mediaserve.h"
#include "lib/drv/pageline/pageline.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/io/reqtime/reqtime.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/drv/rootsetup/rootdriver.h"
#include "lib/drv/rootsetup/rootkeypage.h"
#include "lib/drv/rootsetup/rootkeystore.h"
#include "lib/drv/rootsetup/rootline.h"
#include "lib/drv/rootsetup/rootsetting.h"
#include "lib/drv/rootsetup/rootwatch.h"
#include "lib/drv/rootslots/rootslots.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/socket/socket.h"
#include "lib/edge/access/access.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evhost/evhost.h"

enum { ROOT_EXIT_OK = 0, ROOT_EXIT_FAILED = 1, ROOT_EXIT_USAGE = 2, ROOT_EXIT_HOST = 3, ROOT_EXIT_AGAIN = 4, ROOT_GOING = -1 };

enum {
    ROOT_ORIGINS = 8,
    ROOT_WORD_MAX = 4096,
    ROOT_PATH_BYTES = ROOT_WORD_MAX + 32,
    ROOT_LINE_BYTES = ROOT_WORD_MAX + 1024,
    ROOT_WHY_BYTES = 8192,
    ROOT_PROBLEM_BYTES = 256,
    ROOT_ISSUER_BYTES = 264,
    ROOT_REFUSAL_LIMIT = 8,
    ROOT_START_EXCHANGES = 4,
    ROOT_START_TURNS = 256,
    ROOT_LOW_SPACE_EVERY_MS = 60000,
    ROOT_READY_WITHIN_MS = 120000,
    ROOT_READY_AGAIN_MS = 10000,
    ROOT_PAGES_ORIGIN_BYTES = 256,
    ROOT_PAGES_VIEWER_BYTES = 39,
    ROOT_LOCK_DEADLINE = 1,
    ROOT_MODE_ENFORCE = 1,
    ROOT_MODE_LOG = 2
};

enum {
    ROOT_PLACE_DATA = 1,
    ROOT_PLACE_BLOBS,
    ROOT_PLACE_CREDENTIALS,
    ROOT_PLACE_MEDIA,
    ROOT_PLACE_EXPORTS,
    ROOT_PLACE_KEYS
};

typedef struct root_words {
    int32_t count;
    char **words;
} root_words;

typedef struct root_args {
    const char *dir;
    core_str_t credentials;
    uint16_t port;
    uint8_t origin_count;
    uint8_t reserved;
    uint16_t media_port;
    uint16_t hooks_port;
    uint16_t line_port;
    uint16_t reserved_port[3];
    core_str_t media_origin;
    core_str_t origins[ROOT_ORIGINS];
} root_args;

typedef struct root_said {
    core_str_t line;
    bool error;
    uint8_t reserved[7];
} root_said;

enum { ROOT_HEARD_BYTES = 256 };

typedef struct root_heard {
    char text[ROOT_HEARD_BYTES];
} root_heard;

struct root_times;

typedef struct root_times_ports {
    posix_clock_t *clock;
    posix_fs_t *folder;
    const posix_fs_sys_t *system;
    struct root_times **watched;
    void *program;
    bool (*read_on)(void *program, core_str_t *digits);
} root_times_ports;

typedef struct root_world {
    void *context;
    bool (*open)(void *context, uint8_t place, const char *path, ports_kfs_t *files);
    void (*close)(void *context, uint8_t place);
    void (*say)(void *context, const root_said *said);
    bool (*stopping)(void *context);
    ports_clock_t mono;
    root_times_ports times;
    ports_wall_t wall;
    ports_random_t random;
    ports_lock_t lock;
    plis_t *listener;
    plis_t *media_listener;
    plis_t *hooks_listener;
    plis_t *keys_listener;
    plis_t *pages_listener;
    plis_t *line_listener;
    root_exchanger transport;
    const punix_sys_t *local;
    void *local_context;
    root_heard *heard;
} root_world;

typedef struct root_console {
    const root_world *world;
} root_console;

typedef struct root_access {
    char issuer[EDGETOKEN_ISSUER_MAX];
    char audience[EDGETOKEN_AUDIENCE_MAX];
    char reader[EDGETOKEN_CLIENT_ID_BYTES];
    char desk[EDGETOKEN_CLIENT_ID_BYTES];
    char inbox[EDGETOKEN_CLIENT_ID_BYTES];
    edge_local_table local;
    core_str_t host;
    const char *keys_selector;
    const char *endpoints_selector;
    const char *pace_selector;
    root_kept kept;
    uint16_t front;
    uint8_t mode;
    bool local_allowed;
    uint8_t reserved[4];
    edge_access_config edge;
} root_access;

typedef struct root_media {
    mserve server;
    media_store stored;
    media_store kept_exports;
    exports maker;
    exports_source source;
    mserve_fate fate;
    mserve_text page;
    mserve_text script;
    bool listening;
    bool owing;
    bool strays_due;
} root_media;

typedef struct root_hooks {
    hookserve server;
    uint16_t system;
    uint16_t received_kind;
    uint16_t blob_kind;
    bool bound;
    bool planned;
    bool listening;
    uint8_t reserved[5];
} root_hooks;

typedef struct root_keys {
    const root_key_page *page;
    keyserve server;
    ports_kfs_t files;
    drv_inlet gone;
    root_driver_spec table[DRVLOOP_DRIVERS];
    core_str_t origin;
    core_str_t audience;
    uint16_t port;
    uint8_t table_count;
    bool book_wanted;
    bool planned;
    bool listening;
    bool opened;
    uint8_t reserved[1];
    unsigned char gone_held[KEYSERVE_EVENT_BYTES];
    char dir[ROOT_WORD_MAX + 1];
    char origin_bytes[KEYSERVE_ADDRESS_BYTES];
    char audience_bytes[EDGETOKEN_AUDIENCE_MAX];
} root_keys;

typedef struct root_vault {
    keystore store;
    root_driver_spec table[DRVLOOP_DRIVERS];
    uint8_t table_count;
    bool used;
    uint8_t reserved[6];
} root_vault;

typedef struct root_pages {
    const root_club_page *fitting;
    const root_club_page *page;
    root_page_ports ports;
    ports_kfs_ops_t log_reads;
    pageserve server;
    root_driver_spec table[DRVLOOP_DRIVERS];
    core_str_t origin;
    core_str_t audience;
    core_str_t note;
    core_str_t viewer;
    root_page_link links[ROOT_PAGE_LINKS];
    size_t link_count;
    uint64_t off;
    uint64_t press;
    uint16_t port;
    uint8_t table_count;
    bool planned;
    bool served;
    bool listening;
    char origin_bytes[ROOT_PAGES_ORIGIN_BYTES];
    char audience_bytes[EDGETOKEN_AUDIENCE_MAX];
    char link_bytes[ROOT_PAGE_LINKS][ROOT_PAGE_LINK_BYTES];
    char note_bytes[ROOT_PAGE_NOTE_BYTES];
    char viewer_bytes[ROOT_PAGES_VIEWER_BYTES];
} root_pages;

typedef struct root_pageline {
    const root_line *line;
    pageline server;
    root_driver_spec table[DRVLOOP_DRIVERS];
    uint8_t table_count;
    bool planned;
    bool listening;
    bool in_call;
    uint8_t reserved[4];
} root_pageline;

typedef struct root_line_parked {
    uint64_t next_order;
    uint32_t mask;
    uint32_t reserved;
    pageline_slot slots[PAGELINE_LINES];
} root_line_parked;

typedef struct root_times {
    reqtime times;
    reqtime_line *calls;
    reqtime_line *pages;
    posix_fs_sys_t system;
    uint64_t noted[PAGESERVE_CONNECTIONS];
    uint64_t served_us;
    uint64_t size_due_us;
    reqtime_kept told;
    bool running;
    bool serving;
    bool versioned;
    char version[TIMELIFE_DIGITS];
    uint8_t reserved[5];
} root_times;

typedef struct root_watch {
    const root_watch_plan *plan;
    drv_inlet inlet;
    uint64_t looked_ms;
    bool again;
    bool blind;
    bool unread;
    uint8_t reserved[5];
    unsigned char held[ROOT_WATCH_BYTES];
    _Alignas(8) unsigned char payload[ROOT_WATCH_BYTES];
    _Alignas(ROOT_WATCH_ROOM_ALIGN) unsigned char room[ROOT_WATCH_ROOM_BYTES];
} root_watch;

struct root_memory;

typedef struct root_crew {
    const root_world *world;
    struct root_memory *memory;
    const char *program;
} root_crew;

typedef struct root_held {
    bool media;
    bool hooks;
    bool keys;
    bool pages;
    bool line;
} root_held;

typedef struct root_memory {
    secrets store;
    evhost host;
    drvloop loop;
    drvclock clock;
    sock sockets;
    https calls;
    blobs stores;
    blobs_windows windows;
    root_media media;
    root_hooks hooks;
    root_keys keys;
    root_vault vault;
    root_pages pages;
    root_pageline pageline;
    root_times times;
    root_watch watch;
    root_console console;
    root_crew crew;
    root_counter counter;
    root_hold hold;
    rawfile_guard guard;
    root_args args;
    root_access access;
    root_wiring wiring;
    evhost_config hosting;
    evhost_beside *resume;
    evhost_report report;
    drv_inlet issuer_inlet;
    drv_inlet setting_inlets[ROOT_SETTINGS];
    const root_driver_spec *drivers;
    const root_setting *settings;
    const char *const *identifiers;
    ports_kfs_t data;
    ports_kfs_t blob_files;
    uint64_t push_mark;
    uint64_t low_said_ms;
    uint64_t ready_look_ms;
    uint64_t dropped;
    bool low_space;
    bool disk_failed;
    bool outside_failed;
    bool poisoned;
    bool locked;
    bool listening;
    bool ready_said;
    bool ready_late;
    bool shut;
    root_held held;
    uint8_t driver_count;
    uint16_t identifier_count;
    uint16_t setting_count;
    _Alignas(8) unsigned char issuer_input[ROOT_ISSUER_BYTES];
    _Alignas(8) unsigned char issuer_held[ROOT_ISSUER_BYTES];
    _Alignas(8) unsigned char setting_input[ROOT_SETTING_BYTES];
    _Alignas(8) unsigned char setting_held[ROOT_SETTINGS][ROOT_SETTING_BYTES];
    char path[ROOT_PATH_BYTES];
    char lock_key[ROOT_PATH_BYTES];
    char why[ROOT_WHY_BYTES];
    char problem[ROOT_PROBLEM_BYTES];
    char line[ROOT_LINE_BYTES];
} root_memory;

__attribute__((warn_unused_result)) bool root_args_parse(const root_words *words, root_args *args);
__attribute__((warn_unused_result)) bool root_path_split(char *dir, core_str_t path, core_str_t *name);
__attribute__((warn_unused_result)) uint16_t root_port_named(const root_memory *memory, const char *name);

__attribute__((warn_unused_result)) int32_t root_credentials_load(const root_crew *crew);
__attribute__((warn_unused_result)) int32_t root_access_take(const root_crew *crew);

void root_console_init(root_console *console, const root_world *world);
__attribute__((warn_unused_result)) drv root_console_driver(root_console *console);
__attribute__((warn_unused_result)) const void *root_state_named(root_memory *memory, const char *name, uint32_t bytes);

void root_line_open(const root_crew *crew, core_buf_t *line);
void root_line_put(core_buf_t *line, const char *text);
void root_line_say(const root_crew *crew, core_buf_t *line, bool error);
void root_say(const root_world *world, const root_said *said);
__attribute__((warn_unused_result)) int32_t root_fail(const root_crew *crew, const char *text);
__attribute__((warn_unused_result)) int32_t root_fail_on(const root_crew *crew, const char *text, core_str_t detail);
void root_warn(const root_crew *crew, const char *text);
void root_warn_on(const root_crew *crew, const char *text, core_str_t detail);
void root_say_lines(const root_crew *crew, core_str_t lines);
__attribute__((warn_unused_result)) const char *root_host_rc_name(uint32_t result);

#endif
