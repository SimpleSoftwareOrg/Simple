#ifndef LIB_DRV_ROOTSETUP_ROOTCLUBPAGE_H
#define LIB_DRV_ROOTSETUP_ROOTCLUBPAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/io/reqtime/sums/timesums.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evplan/evplan.h"

enum { ROOT_PAGE_LINKS = 5, ROOT_PAGE_LINK_BYTES = 200, ROOT_PAGE_NOTE_BYTES = 80, ROOT_PAGE_SWITCH_BAD_BYTES = 32, ROOT_PAGE_ROOM_ALIGN = 4096 };

enum { ROOT_PAGE_NEED_NONE = 0 };

typedef struct root_page_link {
    core_str_t name;
    core_str_t address;
    uint8_t need;
    uint8_t reserved[7];
} root_page_link;

typedef bool (*root_page_switch_fn)(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap);

typedef struct root_page_times {
    const timesums *sums;
    const void *watch_room;
    core_str_t version;
    bool known;
    uint8_t days_unread;
    uint8_t reserved[6];
} root_page_times;

typedef struct root_page_log {
    const evplan *plan;
    const ev_version *versions;
    ports_kfs_t files;
    core_str_t name;
    uint64_t starts;
    uint64_t end;
} root_page_log;

typedef struct root_page_ports {
    void *context;
    const void *(*state)(void *context, uint16_t system, const char *name, uint32_t *bytes);
    const ev_system *(*system)(void *context, uint16_t system);
    uint64_t (*events)(void *context, uint16_t system);
    uint64_t (*skipped)(void *context);
    bool (*push)(void *context, const evhost_input *input);
    bool (*store_serves)(void *context, core_str_t name);
    core_str_t (*audience)(void *context);
    root_page_times (*times)(void *context);
    root_page_log (*log)(void *context);
    bool (*has_line)(void *context);
    ports_clock_t mono;
    ports_wall_t wall;
    ports_random_t random;
} root_page_ports;

typedef struct root_page_facts {
    const root_page_ports *ports;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    uint64_t off;
    uint64_t press;
    size_t room_bytes;
} root_page_facts;

struct root_line;

typedef struct root_club_page {
    pageserve_asks asks;
    const struct root_line *line;
    void (*told)(void *context, const root_page_facts *facts);
    bool (*owned)(void *context);
    uint8_t (*need_of)(core_str_t name);
    const struct root_club_page *switched;
    root_page_switch_fn read_off;
    void (*off_note)(uint64_t bits, core_buf_t *out);
    root_page_switch_fn read_press;
    pageserve_presses presses;
    pageserve_text shell;
    const pageserve_file *files;
    size_t file_count;
    const char *files_mark;
    bool (*check)(void *context, char *problem, uint32_t capacity);
    bool (*under_way)(void *context);
    size_t room_bytes;
    size_t room_align;
    size_t room_given;
    int32_t base_offset_s;
    bool viewers;
} root_club_page;

__attribute__((warn_unused_result)) bool root_page_room_fits(void *room, size_t given, size_t bytes, size_t align);
__attribute__((warn_unused_result)) bool root_club_page_fits(const root_club_page *page);
__attribute__((warn_unused_result)) bool root_club_page_seat(root_club_page *seated, const root_club_page *page, void *room, size_t bytes);

#endif
