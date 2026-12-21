#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "tools/deskimage/tests/deskimage_kit.h"

static deskimage_test_state deskimage_kit_state;

deskimage_test_state *deskimage_test_state_get(void) {
    return &deskimage_kit_state;
}

static bool deskimage_kit_sink_write(void *context, const char *data, size_t size) {
    deskimage_test_sink *sink = context;
    if (size > sizeof sink->data - 1u - sink->length) {
        sink->overflow = true;
        return false;
    }
    if (size > 0u) {
        memcpy(sink->data + sink->length, data, size);
    }
    sink->length += size;
    sink->data[sink->length] = '\0';
    return true;
}

static void deskimage_kit_sink_clear(deskimage_test_sink *sink) {
    sink->length = 0;
    sink->overflow = false;
    sink->data[0] = '\0';
}

void deskimage_test_reset(void) {
    deskimage_work_reset(&deskimage_kit_state.work);
    deskimage_kit_sink_clear(&deskimage_kit_state.out_sink);
    deskimage_kit_sink_clear(&deskimage_kit_state.err_sink);
}

int deskimage_test_cli(int count, char **arguments) {
    deskimage_test_state *state = &deskimage_kit_state;
    deskimage_cli_context context = {
        &state->work,
        {&state->out_sink, deskimage_kit_sink_write},
        {&state->err_sink, deskimage_kit_sink_write},
    };
    return deskimage_cli_main(count, arguments, &context);
}

static const char *deskimage_kit_temp_dir(void) {
    const char *base = getenv("TMPDIR");
    return base != NULL && base[0] != '\0' ? base : "/tmp";
}

char *deskimage_test_path(deskimage_test_state *state, uint32_t slot, const char *relative) {
    if (state == NULL || slot >= DESKIMAGE_TEST_PATH_SLOTS) {
        return NULL;
    }
    core_buf_t buffer;
    (void)core_buf_init(&buffer, state->paths[slot], DESKIMAGE_TEST_PATH_BYTES);
    core_buf_put_str(&buffer, core_str_from_cstr(deskimage_kit_temp_dir()));
    if (relative != NULL && relative[0] != '\0') {
        core_buf_put_char(&buffer, '/');
        core_buf_put_str(&buffer, core_str_from_cstr(relative));
    }
    if (core_buf_overflow(&buffer)) {
        return NULL;
    }
    return state->paths[slot];
}

bool deskimage_test_write_bytes(uint32_t slot, const char *relative, const void *data, size_t size) {
    char *path = deskimage_test_path(&deskimage_kit_state, slot, relative);
    if (path == NULL) {
        return false;
    }
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    if (size > 0u && fwrite(data, 1u, size, stream) != size) {
        (void)fclose(stream);
        return false;
    }
    return fclose(stream) == 0;
}

bool deskimage_test_write_exec(uint32_t slot, const char *relative, const void *data, size_t size) {
    if (!deskimage_test_write_bytes(slot, relative, data, size)) {
        return false;
    }
    char *path = deskimage_test_path(&deskimage_kit_state, slot, relative);
    return path != NULL && chmod(path, 0755) == 0;
}

static void deskimage_kit_line(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
    core_buf_put_char(out, '\n');
}

static void deskimage_kit_playbook_tail(core_buf_t *out) {
    deskimage_kit_line(out, "precond session_alive");
    deskimage_kit_line(out, "precond console_unlocked");
    deskimage_kit_line(out, "landmark signed_in_home");
    deskimage_kit_line(out, "control submit_btn 900,640,160,44 "
                            "1111111111111111111111111111111111111111111111111111111111111111:3 "
                            "locate_control Post");
    deskimage_kit_line(out, "screen signed_in_home");
    deskimage_kit_line(out, "check signed_in_home model 0,0,1280,800 session_alive");
    deskimage_kit_line(out, "screen post_published");
    deskimage_kit_line(out, "check post_published hash 0,0,1280,64 "
                            "2222222222222222222222222222222222222222222222222222222222222222");
    deskimage_kit_line(out, "step 1 move submit_btn signed_in_home 2000");
    deskimage_kit_line(out, "step 2 click submit_btn post_published 5000");
    deskimage_kit_line(out, "preview 160,120,960,520 preview_matches title");
    deskimage_kit_line(out, "gate 2 submit_btn submit_ready");
    deskimage_kit_line(out, "readback post_published readback_outcome 15000");
}

bool deskimage_test_make_playbook(char *out, size_t capacity, const char *const *hosts, uint32_t host_count) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, out, capacity);
    deskimage_kit_line(&buffer, "playbook sample_pb 1 1280 800");
    for (uint32_t index = 0; index < host_count; index++) {
        core_buf_put_str(&buffer, core_str_from_cstr("host "));
        core_buf_put_str(&buffer, core_str_from_cstr(hosts[index]));
        core_buf_put_char(&buffer, '\n');
    }
    deskimage_kit_playbook_tail(&buffer);
    return !core_buf_overflow(&buffer);
}

static size_t deskimage_kit_count_marker(const char *text, const char *marker, size_t text_len, size_t marker_len) {
    size_t count = 0;
    for (size_t position = 0; position + marker_len <= text_len; position++) {
        if (memcmp(text + position, marker, marker_len) == 0) {
            count++;
        }
    }
    return count;
}

bool deskimage_test_split_sections(const char *output, deskimage_test_slice *nft, deskimage_test_slice *dns,
                                   deskimage_test_slice *counter) {
    const char *dns_marker = "\n# deskimage: dnsmasq\n";
    const char *counter_marker = "\n# deskimage: counter\n";
    size_t total = strlen(output);
    size_t dns_len = strlen(dns_marker);
    size_t counter_len = strlen(counter_marker);
    if (deskimage_kit_count_marker(output, dns_marker, total, dns_len) != 1u ||
        deskimage_kit_count_marker(output, counter_marker, total, counter_len) != 1u) {
        return false;
    }
    const char *dns_at = strstr(output, dns_marker);
    const char *counter_at = strstr(output, counter_marker);
    if (dns_at == NULL || counter_at == NULL || counter_at < dns_at) {
        return false;
    }
    nft->ptr = output;
    nft->len = (size_t)(dns_at - output);
    dns->ptr = dns_at + 1u;
    dns->len = (size_t)(counter_at - dns->ptr);
    counter->ptr = counter_at + 1u;
    counter->len = total - (size_t)(counter->ptr - output);
    return true;
}

bool deskimage_test_split_counter(deskimage_test_slice counter, deskimage_test_slice *script,
                                  deskimage_test_slice *units) {
    const char *script_marker = "# desk-net-counter\n";
    const char *service_marker = "# desk-net-counter.service\n";
    size_t script_marker_len = strlen(script_marker);
    size_t service_marker_len = strlen(service_marker);
    if (deskimage_kit_count_marker(counter.ptr, script_marker, counter.len, script_marker_len) != 1u ||
        deskimage_kit_count_marker(counter.ptr, service_marker, counter.len, service_marker_len) != 1u) {
        return false;
    }
    const char *script_at = strstr(counter.ptr, script_marker);
    const char *service_at = strstr(counter.ptr, service_marker);
    if (script_at == NULL || service_at == NULL || service_at < script_at) {
        return false;
    }
    script->ptr = script_at + script_marker_len;
    script->len = (size_t)(service_at - script->ptr);
    units->ptr = service_at;
    units->len = counter.len - (size_t)(service_at - counter.ptr);
    return true;
}

static bool deskimage_kit_write_fake_nft(const char *answer) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, deskimage_kit_state.fake_script, DESKIMAGE_TEST_SCRIPT_BYTES);
    core_buf_put_str(&buffer, core_str_from_cstr("#!/bin/sh\nprintf '%s' '"));
    core_buf_put_str(&buffer, core_str_from_cstr(answer));
    core_buf_put_str(&buffer, core_str_from_cstr("'\n"));
    if (core_buf_overflow(&buffer)) {
        return false;
    }
    return deskimage_test_write_exec(1u, "nft", buffer.data, core_buf_len(&buffer));
}

static bool deskimage_kit_build_env(const char *net_name) {
    const char *original = getenv("PATH");
    if (original == NULL) {
        original = "/usr/bin:/bin";
    }
    core_buf_t path_buffer;
    core_buf_t desk_buffer;
    (void)core_buf_init(&path_buffer, deskimage_kit_state.env_path, DESKIMAGE_TEST_ENV_BYTES);
    core_buf_put_str(&path_buffer, core_str_from_cstr("PATH="));
    core_buf_put_str(&path_buffer, core_str_from_cstr(deskimage_kit_temp_dir()));
    core_buf_put_char(&path_buffer, ':');
    core_buf_put_str(&path_buffer, core_str_from_cstr(original));
    (void)core_buf_init(&desk_buffer, deskimage_kit_state.env_desk, DESKIMAGE_TEST_ENV_BYTES);
    core_buf_put_str(&desk_buffer, core_str_from_cstr("DESK_NET_DIR="));
    core_buf_put_str(&desk_buffer, core_str_from_cstr(deskimage_kit_temp_dir()));
    core_buf_put_char(&desk_buffer, '/');
    core_buf_put_str(&desk_buffer, core_str_from_cstr(net_name));
    return !core_buf_overflow(&path_buffer) && !core_buf_overflow(&desk_buffer);
}

static bool deskimage_kit_run_shell(char *script_path, int32_t *exit_code) {
    char *child_arguments[3] = {"/bin/sh", script_path, NULL};
    char *child_environment[3] = {deskimage_kit_state.env_path, deskimage_kit_state.env_desk, NULL};
    pid_t process = fork();
    if (process < 0) {
        return false;
    }
    if (process == 0) {
        execve("/bin/sh", child_arguments, child_environment);
        _exit(127);
    }
    (void)alarm(3);
    int raw_status = 0;
    pid_t waited = -1;
    do {
        waited = waitpid(process, &raw_status, 0);
    } while (waited < 0 && errno == EINTR);
    (void)alarm(0);
    if (waited != process) {
        return false;
    }
    if (WIFEXITED(raw_status)) {
        *exit_code = WEXITSTATUS(raw_status);
    } else if (WIFSIGNALED(raw_status)) {
        *exit_code = -WTERMSIG(raw_status);
    } else {
        *exit_code = -2;
    }
    return true;
}

bool deskimage_test_run_counter(const char *answer, const char *net_name, int32_t *exit_code) {
    char *cli_arguments[3] = {"deskimage", "--resolver", "192.0.2.1"};
    deskimage_test_reset();
    if (deskimage_test_cli(3, cli_arguments) != 0 || deskimage_kit_state.err_sink.length != 0u) {
        return false;
    }
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    deskimage_test_slice script;
    deskimage_test_slice units;
    if (!deskimage_test_split_sections(deskimage_kit_state.out_sink.data, &nft, &dns, &counter) ||
        !deskimage_test_split_counter(counter, &script, &units)) {
        return false;
    }
    if (!deskimage_test_write_bytes(0u, "desk-net-counter", script.ptr, script.len) ||
        !deskimage_kit_write_fake_nft(answer) || !deskimage_kit_build_env(net_name)) {
        return false;
    }
    char *script_path = deskimage_test_path(&deskimage_kit_state, 0u, "desk-net-counter");
    return script_path != NULL && deskimage_kit_run_shell(script_path, exit_code);
}

bool deskimage_test_dir_only(const char *relative, const char *expected_name) {
    char *path = deskimage_test_path(&deskimage_kit_state, 7u, relative);
    if (path == NULL) {
        return false;
    }
    DIR *directory = opendir(path);
    if (directory == NULL) {
        return false;
    }
    uint32_t entries = 0;
    bool matched = false;
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        entries++;
        if (expected_name != NULL && strcmp(entry->d_name, expected_name) == 0) {
            matched = true;
        }
    }
    (void)closedir(directory);
    if (expected_name == NULL) {
        return entries == 0u;
    }
    return entries == 1u && matched;
}

bool deskimage_test_stat(const char *relative, uint32_t *permissions, bool *is_regular) {
    char *path = deskimage_test_path(&deskimage_kit_state, 7u, relative);
    struct stat info;
    if (path == NULL || stat(path, &info) != 0) {
        return false;
    }
    if (permissions != NULL) {
        *permissions = (uint32_t)(info.st_mode & 0777u);
    }
    if (is_regular != NULL) {
        *is_regular = S_ISREG(info.st_mode);
    }
    return true;
}

bool deskimage_test_copy_slice(deskimage_test_slice slice, char *out, size_t capacity) {
    if (slice.len >= capacity) {
        return false;
    }
    if (slice.len > 0u) {
        memcpy(out, slice.ptr, slice.len);
    }
    out[slice.len] = '\0';
    return true;
}

bool deskimage_test_read_equals(const char *relative, const void *expected, size_t size) {
    char *path = deskimage_test_path(&deskimage_kit_state, 7u, relative);
    if (path == NULL) {
        return false;
    }
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    unsigned char buffer[128];
    if (size > sizeof buffer) {
        (void)fclose(stream);
        return false;
    }
    size_t got = fread(buffer, 1u, size, stream);
    int extra = fgetc(stream);
    (void)fclose(stream);
    return got == size && extra == EOF && (size == 0u || memcmp(buffer, expected, size) == 0);
}
