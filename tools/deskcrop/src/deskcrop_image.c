#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/deskcrop/src/deskcrop_internal.h"

static bool deskcrop_check_png_file(const char *path, deskcrop_error *error) {
    posix_fs_lstat_info info;
    posix_fs_lstat_rc checked = posix_fs_lstat(path, &info);
    if (checked == POSIX_FS_LSTAT_REGULAR || checked == POSIX_FS_LSTAT_SYMLINK) {
        return true;
    }
    if (checked == POSIX_FS_LSTAT_MISSING) {
        return deskcrop_fail(error, "PNG file not found");
    }
    if (checked == POSIX_FS_LSTAT_PERM) {
        return deskcrop_fail(error, "cannot read PNG: permission denied");
    }
    if (checked == POSIX_FS_LSTAT_NOT_REGULAR) {
        return deskcrop_fail(error, "PNG path is not a regular file");
    }
    if (checked == POSIX_FS_LSTAT_ARG) {
        return deskcrop_fail(error, "invalid PNG path");
    }
    return deskcrop_fail(error, "cannot read PNG");
}

static bool deskcrop_split_path(const char *path, char *directory, size_t capacity,
                                core_str_t *name) {
    const char *slash = strrchr(path, '/');
    const char *base = path;
    size_t directory_length;
    if (slash == NULL) {
        if (capacity < 2u) return false;
        directory[0] = '.';
        directory[1] = '\0';
    } else {
        directory_length = slash == path ? 1u : (size_t)(slash - path);
        if (directory_length >= capacity) return false;
        memcpy(directory, path, directory_length);
        directory[directory_length] = '\0';
        base = slash + 1u;
    }
    *name = core_str_from_cstr(base);
    return name->len > 0u && name->len <= (size_t)DESKCROP_FILE_NAME_MAX;
}

static bool deskcrop_read_status(ports_kfs_err_t status, deskcrop_error *error) {
    if (status == PORTS_KFS_OK) return true;
    if (status == PORTS_KFS_E_TOO_BIG) {
        return deskcrop_fail(error, "PNG file is larger than 1048576 bytes");
    }
    if (status == PORTS_KFS_E_NOT_FOUND) return deskcrop_fail(error, "PNG file not found");
    return deskcrop_fail(error, "cannot read PNG");
}

bool deskcrop_read_png(deskcrop_work *work, const char *path, deskcrop_error *error) {
    core_str_t name = {NULL, 0u};
    posix_fs_t directory;
    ports_kfs_t files;
    ports_kfs_err_t status;
    if (!deskcrop_check_png_file(path, error)) return false;
    if (!deskcrop_split_path(path, work->path_buffer, sizeof work->path_buffer, &name)) {
        return deskcrop_fail(error, "cannot read PNG: invalid path");
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, work->path_buffer,
                      (uint16_t)0700u) != PORTS_KFS_OK) {
        return deskcrop_fail(error, "cannot open PNG directory");
    }
    files = posix_fs_port(&directory);
    status = files.ops->read_all(files.ctx, name, work->input, sizeof work->input,
                                 &work->input_length);
    posix_fs_close(&directory);
    return deskcrop_read_status(status, error);
}

static bool deskcrop_check_frame(const deskcrop_work *work, deskcrop_error *error) {
    pngrows_info_t info;
    if (pngrows_info(work->input, work->input_length, &info) != PNGROWS_OK) {
        return deskcrop_fail(error, "invalid PNG");
    }
    if (info.width != (uint32_t)DESKCROP_FRAME_WIDTH ||
        info.height != (uint32_t)DESKCROP_FRAME_HEIGHT) {
        return deskcrop_fail(error, "frame is not 1280x800");
    }
    return true;
}

static bool deskcrop_begin_hash(deskcrop_work *work, const deskcrop_options *options,
                                deskcrop_error *error) {
    pixcheck_request request;
    memset(&request, 0, sizeof request);
    request.frame_width = (uint32_t)DESKCROP_FRAME_WIDTH;
    request.frame_height = (uint32_t)DESKCROP_FRAME_HEIGHT;
    request.rect = (pixcheck_rect){options->rect.left, options->rect.top, options->rect.width,
                                   options->rect.height};
    request.kind = PIXCHECK_KIND_HASH;
    if (pixcheck_begin(&work->hash_run, &request) != PIXCHECK_OK) {
        return deskcrop_fail(error, "cannot hash rectangle");
    }
    return true;
}

static bool deskcrop_prepare_capture(deskcrop_work *work, const deskcrop_options *options,
                                     deskcrop_error *error) {
    uint64_t bytes = (uint64_t)options->rect.width * (uint64_t)options->rect.height *
                     (uint64_t)PIXCHECK_RGB_CHANNELS;
    work->rect = options->rect;
    work->capture = options->has_out || options->has_control;
    work->crop_length = 0u;
    if (!work->capture) {
        return true;
    }
    if (bytes > (uint64_t)DESKCROP_CROP_MAX) {
        return deskcrop_fail(error, "rectangle is too large");
    }
    work->crop_length = (size_t)bytes;
    return true;
}

static bool deskcrop_capture_row(deskcrop_work *work, uint32_t row, const uint8_t *rgb,
                                 size_t length) {
    size_t source_offset;
    size_t target_offset;
    size_t span;
    if (!work->capture) {
        return true;
    }
    if (row < work->rect.top || row >= work->rect.top + work->rect.height) {
        return true;
    }
    source_offset = (size_t)work->rect.left * (size_t)PIXCHECK_RGB_CHANNELS;
    span = (size_t)work->rect.width * (size_t)PIXCHECK_RGB_CHANNELS;
    target_offset = (size_t)(row - work->rect.top) * span;
    if (source_offset + span > length || target_offset + span > work->crop_length) {
        return false;
    }
    memcpy(work->crop + target_offset, rgb + source_offset, span);
    return true;
}

static bool deskcrop_row_accept(void *context, uint32_t row, const uint8_t *rgb, size_t length) {
    deskcrop_work *work = context;
    pixcheck_row pixel_row = {row, rgb};
    if (pixcheck_feed(&work->hash_run, &pixel_row) != PIXCHECK_OK) {
        return false;
    }
    return deskcrop_capture_row(work, row, rgb, length);
}

static bool deskcrop_finish_digests(deskcrop_work *work, deskcrop_error *error) {
    if (pixcheck_end(&work->hash_run, &work->hash_result) != PIXCHECK_OK) {
        return deskcrop_fail(error, "failed to finish hash");
    }
    deskcrop_hex_lower(work->hash_result.digest, work->hash_hex);
    if (!work->capture) {
        return true;
    }
    if (!sha256_of(work->crop, work->crop_length, work->blob_digest)) {
        return deskcrop_fail(error, "failed to hash crop");
    }
    deskcrop_hex_lower(work->blob_digest, work->blob_name);
    return true;
}

static bool deskcrop_read_error(pngrows_rc_t status, deskcrop_error *error) {
    if (status == PNGROWS_OK) return true;
    if (status == PNGROWS_SINK_REFUSED) {
        return deskcrop_fail(error, "failed to hash pixel rows");
    }
    return deskcrop_fail(error, "invalid PNG");
}

bool deskcrop_process_png(deskcrop_work *work, const deskcrop_options *options,
                          deskcrop_error *error) {
    pngrows_request_t rows_request;
    inflate_rc inflate_code = INFLATE_OK;
    pngrows_rc_t status;
    if (!deskcrop_check_frame(work, error)) return false;
    if (!deskcrop_begin_hash(work, options, error)) return false;
    if (!deskcrop_prepare_capture(work, options, error)) return false;
    rows_request = (pngrows_request_t){deskcrop_row_accept, work, &inflate_code};
    status = pngrows_read(work->input, work->input_length, &work->png, &rows_request);
    if (!deskcrop_read_error(status, error)) return false;
    return deskcrop_finish_digests(work, error);
}
