#include <string.h>

#include "lib/ds/shrun/src/shrun_internal.h"

static uint8_t frame_index(const shrun *run, const shrun_frame *frame) {
    for (uint8_t index = 0; index < SHRUN_FRAMES; index++) {
        if (&run->frames[index] == frame) return index;
    }
    return 0;
}

static int8_t capture_sink(size_t count) {
    int8_t sink = 0;
    for (size_t index = 0; index < count; index++) sink++;
    return sink;
}

shrun_input *shrun_input_of(shrun *run, const shrun_frame *frame) {
    return &run->frames[frame->input_of].own;
}

core_str_t shrun_capture_text(const shrun *run, size_t sink) {
    const shrun_capture *capture = &run->captures[sink];
    if (capture->length == 0) return (core_str_t){NULL, 0};
    return (core_str_t){run->pool + capture->from, capture->length};
}

bool shrun_put(shrun *run, size_t sink, core_str_t text) {
    shrun_capture *capture = &run->captures[sink];
    size_t end = capture->from + capture->length;
    if (text.len == 0) return true;
    if (text.len > SHRUN_PIPE - capture->length || text.len > run->high - run->low) return shrun_other(run);
    memmove(run->pool + end + text.len, run->pool + end, run->low - end);
    shrun_spend(run, run->low - end);
    memcpy(run->pool + end, text.ptr, text.len);
    for (size_t index = sink + 1u; index < run->capture_count; index++) {
        run->captures[index].from += text.len;
    }
    capture->length += text.len;
    run->low += text.len;
    shrun_spend(run, text.len);
    return true;
}

bool shrun_write_sink(shrun *run, int8_t sink, core_str_t text) {
    if (sink < 0 || text.len == 0) return true;
    return shrun_put(run, (uint8_t)sink, text);
}

void shrun_turn_over(shrun *run, shrun_frame *frame) {
    const shrun_capture *capture = &run->captures[run->capture_count - 1u];
    run->low = capture->from;
    run->high = frame->high - capture->length;
    if (capture->length != 0) memmove(run->pool + run->high, run->pool + capture->from, capture->length);
    frame->own = (shrun_input){.text = {capture->length == 0 ? NULL : run->pool + run->high, capture->length}, .given = true};
    frame->input_of = frame_index(run, frame);
    run->capture_count--;
    shrun_spend(run, capture->length);
}

bool shrun_take_input(shrun *run, shrun_frame *frame, core_str_t text, bool is_file) {
    if (text.len > run->high - run->low) return shrun_other(run);
    run->high -= text.len;
    if (text.len != 0) memmove(run->pool + run->high, text.ptr, text.len);
    frame->own = (shrun_input){
        .text = {text.len == 0 ? NULL : run->pool + run->high, text.len},
        .given = true,
        .is_file = is_file,
    };
    frame->input_of = frame_index(run, frame);
    shrun_spend(run, text.len);
    return true;
}

bool shrun_open_capture(shrun *run, core_str_t path, bool append, int8_t *sink) {
    shrun_capture *capture = NULL;
    if (run->capture_count >= SHRUN_CAPTURES) return shrun_other(run);
    capture = &run->captures[run->capture_count];
    capture->from = run->low;
    capture->length = 0;
    capture->is_file = path.len != 0;
    capture->append = append;
    if (path.len >= TREEROWS_PATH_ROOM) return shrun_other(run);
    if (path.len != 0) memcpy(capture->path, path.ptr, path.len);
    capture->path[path.len] = 0;
    *sink = capture_sink(run->capture_count);
    run->capture_count++;
    return true;
}
