#include <string.h>

#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"

static const posting_route_row *form_setup_route_row(const form_setup_run *run, uint16_t route_id) {
    if (route_id < 1u || route_id > POSTING_ROUTE_ROUTES) return NULL;
    const posting_route_row *row = &run->content->places.routes[route_id - 1u];
    return row->used != 0u && row->route_id == route_id ? row : NULL;
}

static const char *form_setup_sentence(form_setup_run *run) {
    return core_buf_cstr(&run->sentence);
}

static void form_setup_say_text(form_setup_run *run, const char *text) {
    core_buf_put_str(&run->sentence, core_str_from_cstr(text));
}

static void form_setup_say_number(form_setup_run *run, const char *text, uint64_t value) {
    form_setup_say_text(run, text);
    core_buf_put_u64(&run->sentence, value);
}

static const char *form_setup_route_found(form_setup_run *run, const editorial_route_form_set *form,
                                          const posting_route_row *row) {
    if (row == NULL) {
        form_setup_say_number(run, "Refused: route ", form->route_id);
        form_setup_say_text(run, " is not set.\n");
        return form_setup_sentence(run);
    }
    if (row->channel == form->channel) return NULL;
    form_setup_say_number(run, "Refused: route ", form->route_id);
    form_setup_say_number(run, " belongs to channel ", row->channel);
    form_setup_say_number(run, ", not ", form->channel);
    form_setup_say_text(run, ".\n");
    return form_setup_sentence(run);
}

static bool form_setup_bulgarian(const char lang[EDITORIAL_LANG_BYTES]) {
    return memcmp(lang, "bg", EDITORIAL_LANG_BYTES) == 0;
}

static const char *form_setup_language(form_setup_run *run, const editorial_route_form_set *form,
                                       const posting_route_row *row) {
    if (form->lang_two[0] == 0 || form_setup_bulgarian(form->lang_two) != form_setup_bulgarian(row->lang)) return NULL;
    form_setup_say_number(run, "Refused: lang_two adds nothing to route ", form->route_id);
    form_setup_say_text(run, ", which writes in ");
    core_buf_put(&run->sentence, row->lang, EDITORIAL_LANG_BYTES);
    form_setup_say_text(run, "; one of the two languages must be bg and the other not.\n");
    return form_setup_sentence(run);
}

static const char *form_setup_shortest(form_setup_run *run, const editorial_route_form_set *form) {
    bool two = form->lang_two[0] != 0;
    uint32_t least = draft_form_text_min(form);
    if (form->text_max_chars == 0u || form->text_max_chars >= least) return NULL;
    form_setup_say_number(run, "Refused: text_max_chars ", form->text_max_chars);
    form_setup_say_number(run, two ? ": with two languages the smallest is " : ": the smallest is ", least);
    form_setup_say_text(run, ", or 0 for the channel's own limit.\n");
    return form_setup_sentence(run);
}

static uint32_t form_setup_sends(const editorial_channel_desc *desc) {
    if ((desc->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) != 0u) return EDITORIAL_FORM_IMAGES_MAX;
    return desc->image_max;
}

static const char *form_setup_pictures(form_setup_run *run, const editorial_route_form_set *form,
                                       const editorial_channel_desc *desc) {
    bool too_many = form->image_max > form_setup_sends(desc);
    uint32_t bound = too_many ? form_setup_sends(desc) : desc->image_min;
    if (!too_many && form->image_max >= desc->image_min) return NULL;
    form_setup_say_number(run, "Refused: image_max ", form->image_max);
    form_setup_say_number(run, ": channel ", form->channel);
    form_setup_say_number(run, too_many ? " sends at most " : " needs at least ", bound);
    form_setup_say_text(run, bound == 1u ? " picture.\n" : " pictures.\n");
    return form_setup_sentence(run);
}

static const char *form_setup_length(form_setup_run *run, const editorial_route_form_set *form,
                                     const editorial_channel_desc *desc) {
    bool under_picture = form->image_max > 0u && desc->caption_max_chars > 0u;
    uint32_t limit = under_picture ? desc->caption_max_chars : desc->text_max_chars;
    if ((desc->flags & EDITORIAL_CHAN_TEXT_UNLIMITED) != 0u || limit == 0u || form->text_max_chars <= limit) return NULL;
    form_setup_say_number(run, "Refused: text_max_chars ", form->text_max_chars);
    form_setup_say_number(run, ": channel ", form->channel);
    form_setup_say_number(run, " takes at most ", limit);
    form_setup_say_text(run, under_picture ? " characters under a picture.\n" : " characters.\n");
    return form_setup_sentence(run);
}

static const char *form_setup_words_of_post(form_setup_run *run, const editorial_route_form_set *form) {
    const posting_content_channel *channel = &run->content->channels[form->channel - 1u];
    if (form->parts != 0u || (channel->has_desc != 0u && channel->desc.service == POSTING_CONTENT_SERVICE_WITH_EVENT)) {
        return NULL;
    }
    form_setup_say_text(run, "Refused: an empty parts list gives a post without a text. Only a channel that sends the event's "
                             "title, date and button as its own fields (Google event posts) takes it; name title or date in parts.\n");
    return form_setup_sentence(run);
}

static const char *form_setup_channel_fits(form_setup_run *run, const editorial_route_form_set *form) {
    const posting_content_channel *channel = &run->content->channels[form->channel - 1u];
    if (channel->has_desc == 0u) return NULL;
    const char *refusal = form_setup_pictures(run, form, &channel->desc);
    return refusal != NULL ? refusal : form_setup_length(run, form, &channel->desc);
}

const char *form_setup_route_fits(form_setup_run *run, const editorial_route_form_set *form) {
    const posting_route_row *row = form_setup_route_row(run, form->route_id);
    const char *refusal = form_setup_route_found(run, form, row);
    if (refusal == NULL) refusal = form_setup_language(run, form, row);
    if (refusal == NULL) refusal = form_setup_shortest(run, form);
    if (refusal == NULL) refusal = form_setup_channel_fits(run, form);
    if (refusal == NULL) refusal = form_setup_words_of_post(run, form);
    return refusal;
}
