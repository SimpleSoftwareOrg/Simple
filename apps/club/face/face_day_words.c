#include "apps/club/face/face_day_words.h"

const pageblocks_words face_words_my_shifts[1] = {
    {.name = "Your shifts", .area = "the shifts", .calm = "No shift in the next days.", .one = "shift", .many = "shifts"},
};

const pageblocks_words face_words_viewer_shifts[1] = {
    {.name = "Your shifts", .area = "the shifts", .calm = "This login is no person, so it has no shifts.", .one = "shift", .many = "shifts"},
};

const pageblocks_words face_words_night[1] = {{.name = "The events of this night", .area = "the calendar", .calm = "No event on this night."}};

const pageblocks_words face_words_coming[1] = {
    {.name = "The coming nights", .area = "the calendar", .calm = "No coming event in the calendar.", .one = "event", .many = "events"},
};

const pageblocks_words face_words_coming_later[1] = {
    {.name = "The coming nights", .area = "the calendar", .calm = "No event after tonight in the calendar.", .one = "event", .many = "events"},
};

const pageblocks_words face_words_earlier[1] = {
    {.name = "Earlier nights", .area = "the calendar", .calm = "No night is over yet.", .one = "night", .many = "nights",
     .more = "Show earlier nights"},
};

bool face_day_no_shift(uint32_t days, bool works_tonight, core_buf_t *out) {
    if (days < 2) return false;
    core_buf_put_str(out, core_str_from_cstr(works_tonight ? "No other shift in the next " : "No shift in the next "));
    core_buf_put_u64(out, days);
    core_buf_put_str(out, core_str_from_cstr(" days."));
    return !core_buf_overflow(out);
}
