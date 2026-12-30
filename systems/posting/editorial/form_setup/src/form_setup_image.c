#include <string.h>

#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char *const IMAGE_KEYS[3] = {"kind", "channel", "prefix"};

static const char *form_setup_prefix(const form_setup_run *run, editorial_image_form_set *form, core_str_t *prefix) {
    static const form_setup_range channels = {"channel", 1u, EDITORIAL_FORM_CHANNELS_MAX};
    uint64_t channel = 0u;
    if (form_setup_number(run, &channels, &channel) != FORM_SETUP_GIVEN ||
        !posting_values_narrow_u8(channel, &form->channel)) {
        return "Refused: channel must be 1..16.\n";
    }
    if (!form_setup_only(run, IMAGE_KEYS, sizeof IMAGE_KEYS / sizeof IMAGE_KEYS[0])) return "Refused: image_form takes only channel and prefix.\n";
    if (!json_get_str(args_value(&run->args, "prefix"), prefix) ||
        !editorial_image_prefix_settable(prefix->ptr, prefix->len) ||
        !posting_values_narrow_u16(prefix->len, &form->prefix_bytes)) {
        return "Refused: prefix must be up to 160 visible ASCII bytes without ? # or .., ending in / and not "
               "starting with /, or a folder with * for the picture's path and .jpg or .jpeg after it, such as jpeg/*.jpeg; "
               "an empty text clears it.\n";
    }
    return NULL;
}

static void form_setup_say_prefix(form_setup_run *run, uint8_t channel, core_str_t prefix) {
    bool starred = prefix.len > 0u && prefix.ptr[prefix.len - 1u] != '/';
    core_buf_put_str(&run->sentence, core_str_from_cstr("Calendar pictures of channel "));
    core_buf_put_u64(&run->sentence, channel);
    if (prefix.len == 0u) {
        core_buf_put_str(&run->sentence, core_str_from_cstr(" go out as stored.\n"));
        return;
    }
    core_buf_put_str(&run->sentence, core_str_from_cstr(starred ? " go out as " : " go out with the prefix "));
    core_buf_put_str(&run->sentence, prefix);
    if (starred) core_buf_put_str(&run->sentence, core_str_from_cstr(", where * is the picture's path"));
    core_buf_put_str(&run->sentence, core_str_from_cstr(", except finished JPEGs.\n"));
}

void form_setup_apply_image(form_setup_run *run) {
    editorial_image_form_set form = {.channel = 0u};
    core_str_t prefix = {0};
    const char *refusal = form_setup_prefix(run, &form, &prefix);
    unsigned char *tail;
    if (refusal != NULL) {
        form_setup_refuse(run, FORM_SETUP_REASON_BAD_ARGS, refusal);
        return;
    }
    tail = form_setup_emit_image(run->out, &form, form.prefix_bytes);
    if (tail == NULL) return;
    if (prefix.len > 0u) memcpy(tail, prefix.ptr, prefix.len);
    ev_commit(run->out);
    form_setup_say_prefix(run, form.channel, prefix);
    form_setup_accept(run);
}
