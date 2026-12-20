#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/postshadow/postshadow.h"

enum { MAIN_DIR_MODE = 0700, MAIN_PATH_BUF = 4096 };

static postshadow_work main_work;
static posix_fs_t main_dir;
static unsigned char main_export_buf[POSTSHADOW_EXPORT_FILE_MAX];
static char main_dir_path[MAIN_PATH_BUF];

static bool main_write_stdout(void *context, core_str_t line) {
    (void)context;
    if (line.len > 0 && fwrite(line.ptr, 1, line.len, stdout) != line.len) return false;
    return fputc('\n', stdout) != EOF;
}

static bool main_write_stderr(void *context, core_str_t line) {
    (void)context;
    if (line.len > 0 && fwrite(line.ptr, 1, line.len, stderr) != line.len) return false;
    return fputc('\n', stderr) != EOF;
}

static bool split_log_path(const char *path, char *dir_out, size_t dir_cap, core_str_t *name_out) {
    const char *slash = strrchr(path, '/');
    size_t dir_len;
    const char *name;
    if (slash == NULL) {
        if (dir_cap < 2) return false;
        dir_out[0] = '.';
        dir_out[1] = '\0';
        name = path;
    } else {
        dir_len = slash == path ? 1 : (size_t)(slash - path);
        if (dir_len >= dir_cap) return false;
        memcpy(dir_out, path, dir_len);
        dir_out[dir_len] = '\0';
        name = slash + 1;
    }
    *name_out = core_str_from_cstr(name);
    return name_out->len > 0 && name_out->len <= RAWFILE_MAX_NAME_BYTES;
}

static bool probe_file_exists(const char *path) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) return false;
    (void)fclose(stream);
    return true;
}

static bool read_export_file(const char *path, unsigned char *buf, size_t cap, size_t *out_size) {
    FILE *stream = fopen(path, "rb");
    size_t total = 0;
    size_t chunk;
    unsigned char extra = 0;
    if (stream == NULL) return false;
    while (total < cap) {
        chunk = fread(buf + total, 1, cap - total, stream);
        total += chunk;
        if (chunk == 0) break;
    }
    if (ferror(stream) != 0 || (total == cap && fread(&extra, 1, 1, stream) != 0)) {
        (void)fclose(stream);
        return false;
    }
    (void)fclose(stream);
    *out_size = total;
    return true;
}

static int status_to_exit(postshadow_status status) {
    if (status == POSTSHADOW_OK) return POSTSHADOW_EXIT_MATCH;
    if (status == POSTSHADOW_DIFF) return POSTSHADOW_EXIT_DIFF;
    return POSTSHADOW_EXIT_BAD_INPUT;
}

static bool open_inputs(const postshadow_cli_args *parsed, size_t *export_size, core_str_t *file_name,
                        postshadow_sink err_sink) {
    if (!read_export_file(parsed->export_path, main_export_buf, sizeof main_export_buf, export_size)) {
        (void)err_sink.write_line(err_sink.context, core_str_from_cstr("cannot read export file"));
        return false;
    }
    if (!probe_file_exists(parsed->log_path) ||
        !split_log_path(parsed->log_path, main_dir_path, sizeof main_dir_path, file_name)) {
        (void)err_sink.write_line(err_sink.context, core_str_from_cstr("cannot open log file"));
        return false;
    }
    if (posix_fs_open(&main_dir, &posix_fs_sys_libc, NULL, main_dir_path, MAIN_DIR_MODE) != PORTS_KFS_OK) {
        (void)err_sink.write_line(err_sink.context, core_str_from_cstr("cannot open log directory"));
        return false;
    }
    return true;
}

static int run_with_files(const postshadow_cli_args *parsed, postshadow_sink out_sink, postshadow_sink err_sink) {
    core_str_t file_name = {NULL, 0};
    size_t export_size = 0;
    postshadow_run_args run_args;
    postshadow_status status;
    if (!open_inputs(parsed, &export_size, &file_name, err_sink)) return POSTSHADOW_EXIT_BAD_INPUT;
    run_args = (postshadow_run_args){
        .log_source = {posix_fs_port(&main_dir), file_name},
        .export_data = main_export_buf,
        .export_size = export_size,
        .options = &parsed->options,
        .out_sink = out_sink,
        .err_sink = err_sink,
    };
    status = postshadow_run_memory(&run_args, &main_work);
    posix_fs_close(&main_dir);
    return status_to_exit(status);
}

int main(int count, char **arguments) {
    postshadow_sink out_sink = {NULL, main_write_stdout};
    postshadow_sink err_sink = {NULL, main_write_stderr};
    postshadow_cli_args parsed;
    int exit_code;
    if (!postshadow_parse_args(count, arguments, &parsed, err_sink)) return POSTSHADOW_EXIT_BAD_INPUT;
    exit_code = run_with_files(&parsed, out_sink, err_sink);
    if (fflush(stdout) != 0) exit_code = POSTSHADOW_EXIT_BAD_INPUT;
    return exit_code;
}
