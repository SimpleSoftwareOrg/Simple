#ifndef TOOLS_DESKIMAGE_DESKIMAGE_H
#define TOOLS_DESKIMAGE_DESKIMAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/deskimage/base/deskimage_base.h"

enum {
    DESKIMAGE_EXIT_OK = 0,
    DESKIMAGE_EXIT_ERROR = 2
};

typedef struct deskimage_host_entry {
    char name[DESKIMAGE_HOST_CAP];
    uint32_t length;
} deskimage_host_entry;

typedef struct deskimage_hosts {
    deskimage_host_entry entries[DESKIMAGE_MAX_HOSTS];
    uint32_t count;
} deskimage_hosts;

typedef struct deskimage_source {
    const char *data;
    size_t size;
    const char *path;
} deskimage_source;

typedef struct deskimage_parser {
    const char *data;
    uint32_t size;
    uint32_t position;
    uint32_t line;
    const char *path;
    deskimage_error *error;
    deskimage_host_entry local_hosts[DESKIMAGE_MAX_HOSTS_PER_PLAYBOOK];
    uint32_t local_host_count;
    char control_names[DESKIMAGE_MAX_CONTROLS][DESKIMAGE_NAME_CAP];
    uint32_t control_count;
    char screen_names[DESKIMAGE_MAX_SCREENS][DESKIMAGE_NAME_CAP];
    uint32_t screen_count;
    char current_screen[DESKIMAGE_NAME_CAP];
    uint32_t current_screen_length;
    uint32_t current_check_count;
    uint32_t precond_mask;
    uint32_t precond_count;
    uint32_t check_kinds;
    uint32_t step_count;
    uint32_t readback_count;
    core_str_t tokens[DESKIMAGE_TOKEN_CAP];
    uint32_t token_count;
    bool token_overflow;
} deskimage_parser;

typedef struct deskimage_options {
    const char *interface_name;
    const char *resolver_text;
    const char *upstream_text;
    const char *playbook_paths[DESKIMAGE_MAX_PLAYBOOK_FILES];
    uint32_t playbook_count;
} deskimage_options;

typedef struct deskimage_work {
    deskimage_hosts hosts;
    deskimage_parser parser;
    deskimage_error error;
    deskimage_options options;
    deskimage_address resolver;
    deskimage_address upstream;
    core_buf_t output;
    char output_storage[DESKIMAGE_OUTPUT_BYTES];
    char input_data[DESKIMAGE_MAX_PLAYBOOK_BYTES];
    char path_buffer[DESKIMAGE_PATH_BYTES];
} deskimage_work;

typedef struct deskimage_sink {
    void *context;
    bool (*write)(void *context, const char *data, size_t size);
} deskimage_sink;

typedef struct deskimage_cli_context {
    deskimage_work *work;
    deskimage_sink out_sink;
    deskimage_sink err_sink;
} deskimage_cli_context;

typedef struct deskimage_render_config {
    const char *interface_name;
    const deskimage_address *resolver;
    const deskimage_address *upstream;
    const deskimage_hosts *hosts;
} deskimage_render_config;

void deskimage_work_init(deskimage_work *work);
void deskimage_work_reset(deskimage_work *work);
bool deskimage_validate_hostname(deskimage_work *work, core_str_t candidate);
bool deskimage_validate_interface(deskimage_work *work, core_str_t candidate);
bool deskimage_parse_address(deskimage_work *work, const char *role, core_str_t candidate, deskimage_address *out);
bool deskimage_parse_playbook(deskimage_work *work, const deskimage_source *source);
bool deskimage_render_nftables(core_buf_t *out, const char *interface_name, const deskimage_address *resolver);
bool deskimage_render_dnsmasq(core_buf_t *out, const deskimage_render_config *config);
bool deskimage_render_counter(core_buf_t *out);
int deskimage_cli_main(int count, char **arguments, const deskimage_cli_context *context);

#endif
