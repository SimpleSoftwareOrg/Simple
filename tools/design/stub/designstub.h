#ifndef TOOLS_DESIGN_STUB_DESIGNSTUB_H
#define TOOLS_DESIGN_STUB_DESIGNSTUB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "tools/design/check/designcheck.h"

enum {
    DESIGNSTUB_MAX_SUBSYSTEMS = EV_MAX_SUBSYSTEMS,
    DESIGNSTUB_MAX_LIBRARIES = EV_MAX_LIBRARIES,
    DESIGNSTUB_MAX_MODULES = DESIGNFIT_PARTS,
    DESIGNSTUB_MAX_EVENTS = 256,
    DESIGNSTUB_MAX_ALL_FIELDS = 2048,
    DESIGNSTUB_MAX_FIELDS = EV_MAX_FIELDS,
    DESIGNSTUB_MAX_FIXED_BYTES = EV_MAX_FIXED_BYTES,
    DESIGNSTUB_MAX_HANDLERS = EV_MAX_HANDLERS,
    DESIGNSTUB_ON_HANDLERS = 40,
    DESIGNSTUB_MODULE_FILES = 8,
    DESIGNSTUB_CATALOG_FILES = 4,
    DESIGNSTUB_MAX_FILES = DESIGNSTUB_MODULE_FILES * DESIGNSTUB_MAX_MODULES +
                           DESIGNSTUB_CATALOG_FILES * (DESIGNSTUB_MAX_SUBSYSTEMS + DESIGNSTUB_MAX_LIBRARIES) + 2,
    DESIGNSTUB_NONE = 0x7FFFFFFF,
    DESIGNSTUB_POOL_BYTES = 1048576,
    DESIGNSTUB_PATH_BYTES = 256,
    DESIGNSTUB_MSG_BYTES = 320,
    DESIGNSTUB_OUT_BYTES = 65536,
    DESIGNSTUB_LINE_BYTES = 160,
    DESIGNSTUB_MAX_PART_NAME = DESIGNFORM_NAME_BYTES,
    DESIGNSTUB_MAX_IDENT = EV_MAX_NAME_BYTES,
    DESIGNSTUB_MAX_FOLDER = DESIGNFORM_FOLDER_BYTES,
    DESIGNSTUB_SYMBOL_BYTES = 2 * DESIGNSTUB_MAX_IDENT + 16,
    DESIGNSTUB_EVENT_SYMBOLS = 3,
    DESIGNSTUB_LIBRARY_SYMBOLS = 3,
    DESIGNSTUB_SUBSYSTEM_SYMBOLS = 5 + DESIGNSTUB_MAX_EVENTS,
    DESIGNSTUB_MODULE_SYMBOLS = 7 + 2 * DESIGNSTUB_MAX_HANDLERS,
    DESIGNSTUB_MAX_SYMBOLS = DESIGNSTUB_EVENT_SYMBOLS * DESIGNSTUB_MAX_EVENTS + DESIGNSTUB_LIBRARY_SYMBOLS * DESIGNSTUB_MAX_LIBRARIES +
                             DESIGNSTUB_SUBSYSTEM_SYMBOLS * DESIGNSTUB_MAX_SUBSYSTEMS + DESIGNSTUB_MODULE_SYMBOLS * DESIGNSTUB_MAX_MODULES
};

_Static_assert(2 * DESIGNFORM_FIELDS <= DESIGNSTUB_MAX_FIELDS, "each field of a design line brings at most one padding");
_Static_assert(DESIGNFORM_EVENTS <= DESIGNSTUB_MAX_HANDLERS, "a design file names no more events than a module may handle");
_Static_assert(DESIGNSTUB_MAX_FOLDER + 2 * DESIGNSTUB_MAX_IDENT + 32 < DESIGNSTUB_PATH_BYTES, "every generated path fits");

typedef struct designstub_error {
    char file[DESIGNSTUB_PATH_BYTES];
    uint32_t line;
    const char *rule;
    char message[DESIGNSTUB_MSG_BYTES];
} designstub_error;

typedef struct designstub_field {
    char name[DESIGNSTUB_MAX_IDENT + 1u];
    uint32_t offset;
    uint32_t count;
    int64_t low;
    int64_t high;
    uint8_t scalar;
    uint8_t role;
    bool bounded;
    uint8_t reserved;
} designstub_field;

typedef struct designstub_event {
    char name[DESIGNSTUB_MAX_IDENT + 1u];
    char c_name[DESIGNSTUB_MAX_IDENT + 1u];
    char upper_name[DESIGNSTUB_MAX_IDENT + 1u];
    uint32_t file;
    uint32_t line;
    uint32_t first_field;
    uint32_t field_count;
    uint32_t fixed_bytes;
    uint32_t library;
    bool used;
    uint8_t reserved[3];
} designstub_event;

typedef struct designstub_library {
    char name[DESIGNSTUB_MAX_IDENT + 1u];
    uint32_t first_event;
    uint32_t event_count;
} designstub_library;

typedef struct designstub_subsys {
    char name[DESIGNSTUB_MAX_IDENT + 1u];
    char system_name[DESIGNSTUB_MAX_IDENT + 1u];
    char subsys_name[DESIGNSTUB_MAX_IDENT + 1u];
    char c_name[DESIGNSTUB_MAX_IDENT + 1u];
    char upper_name[DESIGNSTUB_MAX_IDENT + 1u];
    char folder[DESIGNSTUB_PATH_BYTES];
    uint32_t file;
    uint32_t event_count;
    bool uses[DESIGNSTUB_MAX_EVENTS];
} designstub_subsys;

typedef struct designstub_module {
    char part_name[DESIGNSTUB_MAX_PART_NAME + 1u];
    char name[DESIGNSTUB_MAX_IDENT + 1u];
    char folder[DESIGNSTUB_PATH_BYTES];
    uint32_t file;
    uint32_t line;
    uint32_t part;
    uint32_t subsys;
    uint32_t handler_count;
    uint32_t handlers[DESIGNSTUB_MAX_HANDLERS];
    bool refuses[DESIGNSTUB_MAX_HANDLERS];
} designstub_module;

typedef struct designstub_file {
    char path[DESIGNSTUB_PATH_BYTES];
    char part_name[DESIGNSTUB_MAX_PART_NAME + 1u];
    char design_file[DESIGNSTUB_PATH_BYTES];
    uint32_t offset;
    uint32_t length;
} designstub_file;

typedef struct designstub_call {
    char *const *words;
    int count;
    bool to_errors;
    char *out;
    size_t out_bytes;
    core_str_t text;
} designstub_call;

typedef struct designstub_state {
    designcheck_state check;
    designstub_error error;
    bool has_error;
    uint8_t reserved[3];
    uint32_t field_count;
    uint32_t event_count;
    uint32_t library_count;
    uint32_t subsys_count;
    uint32_t module_count;
    uint32_t file_count;
    uint32_t pool_used;
    uint32_t symbol_count;
    designstub_field fields[DESIGNSTUB_MAX_ALL_FIELDS];
    designstub_event events[DESIGNSTUB_MAX_EVENTS];
    designstub_library libraries[DESIGNSTUB_MAX_LIBRARIES];
    designstub_subsys subsystems[DESIGNSTUB_MAX_SUBSYSTEMS];
    designstub_module modules[DESIGNSTUB_MAX_MODULES];
    designstub_file files[DESIGNSTUB_MAX_FILES];
    uint64_t symbols[DESIGNSTUB_MAX_SYMBOLS];
    uint32_t event_of[DESIGNCHECK_EVENTS];
    uint32_t file_order[DESIGNCHECK_FILES];
    uint32_t part_of[DESIGNCHECK_FILES];
    char pool[DESIGNSTUB_POOL_BYTES];
    designform form_buf;
    designstub_field scratch_fields[DESIGNSTUB_MAX_FIELDS];
    designstub_event scratch_event;
    designstub_file scratch_file;
    core_str_t scratch_figures[DESIGNCHECK_FIGURES];
    char scratch_message[DESIGNSTUB_MSG_BYTES];
    char scratch_path[DESIGNSTUB_PATH_BYTES];
    bool taken[DESIGNSTUB_MAX_EVENTS];
} designstub_state;

void designstub_reset(designstub_state *state);
bool designstub_is_c_keyword(core_str_t word);
bool designstub_name_valid(core_str_t name, size_t max_bytes, core_str_t *bad_word);
bool designstub_rel_path_valid(core_str_t path);

int designstub_build_inputs(const designcheck_input_file *files, uint32_t file_count,
                            const designcheck_options *options, designstub_state *state);
int designstub_build_folder(const char *folder, const designcheck_options *options, designstub_state *state);
int designstub_write_dir(const char *out_dir, const designstub_state *state, designstub_error *error);
int designstub_write_path(int root_fd, const char *rel_path, core_str_t data, designstub_error *error);
int designstub_command(designstub_call *call, designstub_state *state);

core_str_t designstub_file_text(const designstub_state *state, uint32_t index);
int32_t designstub_find_file(const designstub_state *state, const char *path);
bool designstub_format_error(const designstub_error *error, core_buf_t *into);

#endif
