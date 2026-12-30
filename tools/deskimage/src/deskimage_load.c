#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/deskimage/src/deskimage_internal.h"

static bool deskimage_cannot_read(deskimage_work *work, const char *path, const char *reason) {
    core_buf_t buf;
    deskimage_error_start_file(&work->error, &buf, path);
    core_buf_put_str(&buf, core_str_from_cstr("cannot read file: "));
    core_buf_put_str(&buf, core_str_from_cstr(reason));
    return false;
}

static bool deskimage_split_path(const char *path, deskimage_work *work, const char **name_out) {
    const char *slash = strrchr(path, '/');
    if (slash == NULL) {
        work->path_buffer[0] = '.';
        work->path_buffer[1] = '\0';
        *name_out = path;
        return true;
    }
    size_t directory_length = slash == path ? 1u : (size_t)(slash - path);
    if (directory_length >= sizeof work->path_buffer) {
        return false;
    }
    memcpy(work->path_buffer, slash == path ? "/" : path, directory_length);
    work->path_buffer[directory_length] = '\0';
    *name_out = slash + 1;
    return true;
}

static const char *deskimage_read_reason(ports_kfs_err_t status) {
    if (status == PORTS_KFS_E_NOT_FOUND) {
        return "No such file or directory";
    }
    if (status == PORTS_KFS_E_NAME || status == PORTS_KFS_E_ARG) {
        return "Invalid argument";
    }
    if (status == PORTS_KFS_E_NO_SPACE) {
        return "No space left on device";
    }
    return "Input/output error";
}

static bool deskimage_read_playbook(deskimage_work *work, const char *path, ports_kfs_t files,
                                    core_str_t name) {
    size_t length = 0;
    ports_kfs_err_t status = files.ops->read_all(files.ctx, name, work->input_data,
                                                 sizeof work->input_data, &length);
    if (status == PORTS_KFS_E_TOO_BIG) {
        return deskimage_error_file_text(&work->error, path, "file size must be 1..32768 bytes");
    }
    if (status != PORTS_KFS_OK) {
        return deskimage_cannot_read(work, path, deskimage_read_reason(status));
    }
    deskimage_source source = {work->input_data, length, path};
    return deskimage_parse_playbook(work, &source);
}

static bool deskimage_check_lstat(deskimage_work *work, const char *path) {
    posix_fs_lstat_info info;
    posix_fs_lstat_rc checked = posix_fs_lstat(path, &info);
    if (checked == POSIX_FS_LSTAT_REGULAR || checked == POSIX_FS_LSTAT_SYMLINK) {
        return true;
    }
    if (checked == POSIX_FS_LSTAT_MISSING) {
        return deskimage_cannot_read(work, path, "No such file or directory");
    }
    if (checked == POSIX_FS_LSTAT_PERM) {
        return deskimage_cannot_read(work, path, "Permission denied");
    }
    if (checked == POSIX_FS_LSTAT_NOT_REGULAR) {
        return deskimage_cannot_read(work, path, "Is a directory");
    }
    if (checked == POSIX_FS_LSTAT_ARG) {
        return deskimage_cannot_read(work, path, "Invalid argument");
    }
    return deskimage_cannot_read(work, path, "Input/output error");
}

static bool deskimage_load_one(deskimage_work *work, const char *path) {
    if (!deskimage_check_lstat(work, path)) {
        return false;
    }
    const char *name_text = NULL;
    if (!deskimage_split_path(path, work, &name_text)) {
        return deskimage_cannot_read(work, path, "File name too long");
    }
    posix_fs_t directory;
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){work->path_buffer, 0700}) != PORTS_KFS_OK) {
        return deskimage_cannot_read(work, path, "Input/output error");
    }
    ports_kfs_t files = posix_fs_port(&directory);
    bool result = deskimage_read_playbook(work, path, files, core_str_from_cstr(name_text));
    posix_fs_close(&directory);
    return result;
}

bool deskimage_load_playbooks(deskimage_work *work) {
    for (uint32_t index = 0; index < work->options.playbook_count; index++) {
        if (!deskimage_load_one(work, work->options.playbook_paths[index])) {
            return false;
        }
    }
    return true;
}
