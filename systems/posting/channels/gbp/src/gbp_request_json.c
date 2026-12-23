#include "lib/fmt/jw/jw.h"
#include "systems/posting/channels/gbp/src/gbp_request_part.h"

static void write_date(json_writer_t *writer, const char *key, const gbp_civil *civil) {
    json_w_key(writer, core_str_from_cstr(key)); json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("year")); json_w_i64(writer, civil->year);
    json_w_key(writer, core_str_from_cstr("month")); json_w_u64(writer, civil->month);
    json_w_key(writer, core_str_from_cstr("day")); json_w_u64(writer, civil->day);
    json_w_end_object(writer);
}

static void write_time(json_writer_t *writer, const char *key, const gbp_civil *civil) {
    json_w_key(writer, core_str_from_cstr(key)); json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("hours")); json_w_u64(writer, civil->hours);
    json_w_key(writer, core_str_from_cstr("minutes")); json_w_u64(writer, civil->minutes);
    json_w_key(writer, core_str_from_cstr("seconds")); json_w_u64(writer, civil->seconds);
    json_w_key(writer, core_str_from_cstr("nanos")); json_w_u64(writer, 0);
    json_w_end_object(writer);
}

static void write_event(json_writer_t *writer, core_str_t title, const gbp_civil *start_local,
                        const gbp_civil *end_local) {
    json_w_key(writer, core_str_from_cstr("event")); json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("title")); json_w_string(writer, title);
    json_w_key(writer, core_str_from_cstr("schedule")); json_w_begin_object(writer);
    write_date(writer, "startDate", start_local); write_time(writer, "startTime", start_local);
    write_date(writer, "endDate", end_local); write_time(writer, "endTime", end_local);
    json_w_end_object(writer); json_w_end_object(writer);
}

static void write_kind(json_writer_t *writer, const gbp_post_input *input, const gbp_civil *start_local,
                       const gbp_civil *end_local) {
    const char *kind = input->is_written != 0 ? "STANDARD" : "EVENT";
    json_w_key(writer, core_str_from_cstr("topicType")); json_w_string(writer, core_str_from_cstr(kind));
    if (input->is_written == 0) write_event(writer, input->title, start_local, end_local);
}

static void write_media(json_writer_t *writer, core_str_t url) {
    json_w_key(writer, core_str_from_cstr("media")); json_w_begin_array(writer);
    json_w_begin_object(writer); json_w_key(writer, core_str_from_cstr("mediaFormat"));
    json_w_string(writer, core_str_from_cstr("PHOTO")); json_w_key(writer, core_str_from_cstr("sourceUrl"));
    json_w_string(writer, url); json_w_end_object(writer);
    json_w_end_array(writer);
}

static void write_summary(json_writer_t *writer, core_str_t summary) {
    if (summary.len == 0) return;
    json_w_key(writer, core_str_from_cstr("summary"));
    json_w_string(writer, summary);
}

static void write_cta(json_writer_t *writer, core_str_t url) {
    json_w_key(writer, core_str_from_cstr("callToAction")); json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("actionType")); json_w_string(writer, core_str_from_cstr("LEARN_MORE"));
    json_w_key(writer, core_str_from_cstr("url")); json_w_string(writer, url);
    json_w_end_object(writer);
}

gbp_req_reason gbp_req_write_post_json(const gbp_post_input *input, const gbp_civil *start_local,
                                       const gbp_civil *end_local, core_buf_t *out) {
    json_writer_t writer; core_str_t lang = input->lang.len > 0 ? input->lang : core_str_from_cstr("en");
    if (!json_w_init(&writer, out)) return GBP_REQ_BAD_ARG; json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("languageCode")); json_w_string(&writer, lang);
    write_summary(&writer, input->summary);
    write_kind(&writer, input, start_local, end_local);
    if (input->media_count == 1) write_media(&writer, input->media_url);
    if (input->cta_url.len > 0) write_cta(&writer, input->cta_url); json_w_end_object(&writer);
    return json_w_done(&writer) ? GBP_REQ_OK : GBP_REQ_TOO_LARGE;
}
