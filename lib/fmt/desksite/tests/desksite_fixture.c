#include <string.h>

#include "lib/fmt/desksite/tests/desksite_fixture.h"

const char desksite_example_text[] =
    "desksite local_form 1\n"
    "host \"form.test.example\" site \"our own test form\"\n"
    "host \"*.media.test.example\" picture \"pictures of the form\"\n"
    "host \"player.test.example\" data \"the film in a frame\"\n"
    "refuse \"ads.test.example\" \"advertising\"\n"
    "path /new\n"
    "path /event/\n"
    "path /pay\n"
    "path /home\n"
    "path /out/form.test.example\n"
    "never /event/delete/\n"
    "never /event/close\n"
    "forbidden \"Delete\"\n"
    "forbidden \"Pay now\"\n"
    "untargeted \"Show more\" \"opens a part of the same page\"\n"
    "form /new stays\n"
    "form /pay moves\n"
    "form /home unknown\n";

const char desksite_plan_text[] =
    "deskplan local_form create 2\n"
    "host form.test.example\n"
    "host *.media.test.example\n"
    "frame_host \"player.test.example\"\n"
    "start https://form.test.example/new\n"
    "signed_in text \"Signed in as test_club\"\n"
    "control title entry \"Title\"\n"
    "control kind combo \"Category\"\n"
    "control publish button \"Publish\"\n"
    "control remove button \"Delete\"\n"
    "forbidden \"Delete\"\n"
    "screen form /new title kind publish remove\n"
    "screen live /event/show/\n"
    "step open form 8000\n"
    "step type title title\n"
    "step select kind \"Party\"\n"
    "compare title title\n"
    "gate publish form 15000\n"
    "readback live title\n";

core_str_t desksite_fixture_example(void) {
    return core_str_from_cstr(desksite_example_text);
}

core_str_t desksite_fixture_str(const desksite_fixture_t *room) {
    return (core_str_t){room->bytes, room->len};
}

static void desksite_fixture_put(desksite_fixture_t *room, core_str_t text) {
    if (text.len > 0 && text.len <= sizeof room->bytes - room->len) {
        memcpy(room->bytes + room->len, text.ptr, text.len);
        room->len += text.len;
    }
}

void desksite_fixture_add(desksite_fixture_t *room, const char *text) {
    desksite_fixture_put(room, core_str_from_cstr(text));
}

core_str_t desksite_fixture_swap(desksite_fixture_t *room, core_str_t base, const char *from, const char *into) {
    core_str_t head = {NULL, 0};
    core_str_t tail = {NULL, 0};
    room->len = 0;
    if (!core_str_split_once(base, core_str_from_cstr(from), &head, &tail)) {
        return (core_str_t){NULL, 0};
    }
    desksite_fixture_put(room, head);
    desksite_fixture_add(room, into);
    desksite_fixture_put(room, tail);
    return desksite_fixture_str(room);
}
