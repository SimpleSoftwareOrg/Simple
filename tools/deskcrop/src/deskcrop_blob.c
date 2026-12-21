#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/deskcrop/src/deskcrop_internal.h"

static bool deskcrop_access_output_dir(const char *directory_path, deskcrop_error *error) {
    posix_fs_lstat_info info;
    posix_fs_lstat_rc checked = posix_fs_lstat(directory_path, &info);
    if (checked == POSIX_FS_LSTAT_MISSING) {
        return deskcrop_fail(error, "output directory does not exist");
    }
    if (checked == POSIX_FS_LSTAT_ARG) {
        return deskcrop_fail(error, "invalid output directory");
    }
    if (checked == POSIX_FS_LSTAT_PERM || checked == POSIX_FS_LSTAT_IO) {
        return deskcrop_fail(error, "cannot access output directory");
    }
    return true;
}

static bool deskcrop_existing_equal(const deskcrop_work *work, size_t existing_length) {
    if (existing_length != work->crop_length) {
        return false;
    }
    return memcmp(work->existing, work->crop, work->crop_length) == 0;
}

static bool deskcrop_store_in_dir(deskcrop_work *work, ports_kfs_t files, core_str_t name,
                                  deskcrop_error *error) {
    size_t existing_length = 0u;
    ports_kfs_err_t status = files.ops->read_all(files.ctx, name, work->existing,
                                                 sizeof work->existing, &existing_length);
    if (status == PORTS_KFS_OK) {
        if (deskcrop_existing_equal(work, existing_length)) return true;
        return deskcrop_fail(error, "blob already exists with different bytes");
    }
    if (status == PORTS_KFS_E_TOO_BIG) {
        return deskcrop_fail(error, "blob already exists with different bytes");
    }
    if (status != PORTS_KFS_E_NOT_FOUND) return deskcrop_fail(error, "cannot check existing blob");
    if (files.ops->replace(files.ctx, name, work->crop, work->crop_length,
                           DESKCROP_BLOB_MODE) != PORTS_KFS_OK) {
        return deskcrop_fail(error, "cannot write blob");
    }
    return true;
}

bool deskcrop_store_blob(deskcrop_work *work, const char *directory_path,
                         deskcrop_error *error) {
    posix_fs_t directory;
    ports_kfs_t files;
    core_str_t name;
    bool stored;
    if (!deskcrop_access_output_dir(directory_path, error)) {
        return false;
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, directory_path,
                      (uint16_t)0700u) != PORTS_KFS_OK) {
        return deskcrop_fail(error, "output directory is not a directory");
    }
    files = posix_fs_port(&directory);
    name = core_str_from_cstr(work->blob_name);
    stored = deskcrop_store_in_dir(work, files, name, error);
    posix_fs_close(&directory);
    return stored;
}
