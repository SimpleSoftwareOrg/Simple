#include "lib/view/blockpage/strip/blockpage_strip.h"

#include "lib/view/screenframe/screenframe_put.h"

enum { STRIP_WIDE_FROM = 600, STRIP_TWO_ROWS_FROM = 380, STRIP_LONG_COUNT_FROM = 420, STRIP_TWO_FIGURES = 99, STRIP_COUNT_BYTES = 32 };

static const core_str_t strip_none = {0};

static const char strip_list[] =
    ",{'id':'_try','component':'Card','juiTone':'warning','child':'_try__in'},{'id':'_try__rule','component':'Divider'}"
    ",{'id':'_try__row','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}"
    ",{'id':'_try__lines','component':'List','children':{'path':'/_/try','componentId':'_try__row'}}"
    ",{'id':'_try__list','component':'Column','juiShown':{'@path':'/try/open'},'children':[";

static const char strip_wide[] =
    ",{'id':'_try__in','component':'Column','children':['_try__one','_try__more','_try__list']}"
    ",{'id':'_try__one','component':'Row','align':'center','justify':'spaceBetween','children':['_try__left','_try__ends']}"
    ",{'id':'_try__left','component':'Row','align':'center','children':['_try__says','_try__pick','_try__what']}"
    ",{'id':'_try__says','component':'Text','text':'~'}";

static const char strip_phone[] =
    ",{'id':'_try__in','component':'Column','children':['_try__list','_try__one','_try__more','_try__two']}"
    ",{'id':'_try__one','component':'Row','align':'center','children':['_try__says','_try__ends']}"
    ",{'id':'_try__two','component':'Row','align':'center','justify':'spaceBetween','children':['_try__pick','_try__what']}"
    ",{'id':'_try__says','component':'Text','weight':1,'text':'~'}";

static const char strip_small[] =
    ",{'id':'_try__in','component':'Column','children':['_try__list','_try__one','_try__more','_try__pick','_try__two']}"
    ",{'id':'_try__one','component':'Row','align':'center','children':['_try__says','_try__what']}"
    ",{'id':'_try__two','component':'Row','align':'center','justify':'end','children':['_try__ends']}"
    ",{'id':'_try__says','component':'Text','weight':1,'text':'~'}";

static const char strip_what[] =
    ",{'id':'_try__what','component':'Button','variant':'borderless','child':'_try__what_t'"
    ",'action':{'event':{'name':'_try','context':{'open':{'@path':'/try/open'}}}}}"
    ",{'id':'_try__what_t','component':'Text','juiVerbatim':true";

static const char strip_count[] =
    ",'text':{'@call':'juiChoose','args':{'if':{'@path':'/try/open'},'then':'~ \u25be','else':'~ \u25b8'}}}";

static const char strip_ends[] =
    ",{'id':'_try__ends','component':'Column','juiShown':{'@path':'/try/all'},'children':['_try__deeds']}"
    ",{'id':'_try__deeds','component':'Row','align':'center','children':[";

static const char strip_drop[] =
    ",{'id':'_try__drop','component':'Button','child':'_try__drop_t','action':{'event':{'name':'screens.drop','context':{'number':'~'}}}}"
    ",{'id':'_try__drop_t','component':'Text','text':'Discard'}";

static const char strip_keep[] =
    ",{'id':'_try__keep','component':'Button','variant':'primary','child':'_try__keep_t'"
    ",'action':{'event':{'name':'screens.keep','context':{'number':'~'}}}},{'id':'_try__keep_t','component':'Text','text':'Keep'}";

const char *blockpage_mark_words(uint8_t mark) {
    if (mark == BLOCKPAGE_NEW) return "New";
    if (mark == BLOCKPAGE_MOVED) return "Moved";
    return mark == BLOCKPAGE_CHANGED ? "Changed" : "";
}

const char *blockpage_mark_tail(uint8_t mark) {
    if (mark == BLOCKPAGE_NEW) return " \u00b7 New";
    if (mark == BLOCKPAGE_MOVED) return " \u00b7 Moved";
    return mark == BLOCKPAGE_CHANGED ? " \u00b7 Changed" : "";
}

static void strip_go(core_buf_t *out, core_str_t address, bool turns) {
    frame_put(out, ",'action':{'event':{'name':'_go','context':{'to':", strip_none);
    frame_put_string(out, address);
    frame_put(out, turns ? ",'turn':true}}}}" : "}}}}", strip_none);
}

typedef struct strip_choice {
    const char *part;
    const char *name;
    core_str_t address;
    bool shown;
} strip_choice;

static void strip_side(core_buf_t *out, const strip_choice *side) {
    core_str_t part = core_str_from_cstr(side->part);
    core_str_t name = core_str_from_cstr(side->name);
    frame_put(out, ",{'id':'_try__~','component':'Button'", part);
    frame_put(out, side->shown ? ",'child':'_try__~_in'" : ",'child':'_try__~_t'", part);
    frame_put(out, side->shown ? ",'@accessibility':{'label':'~, shown now'}" : ",'@accessibility':{'label':'Show ~'}", name);
    strip_go(out, side->address, true);
    frame_put(out, ",{'id':'_try__~_t','component':'Text'", part);
    frame_put(out, ",'text':'~'}", name);
    if (!side->shown) return;
    frame_put(out, ",{'id':'_try__~_in','component':'Row','align':'center','children':['_try__sign','_try__~_t']}", part);
    frame_put(out, ",{'id':'_try__sign','component':'Icon','name':'check'}", strip_none);
}

static void strip_pick(core_buf_t *out, const blockpage_strip *strip) {
    const strip_choice before = {.part = "before", .name = "Before", .address = strip->before, .shown = strip->shows_before};
    const strip_choice after = {.part = "after", .name = "After", .address = strip->after, .shown = !strip->shows_before};
    frame_put(out, ",{'id':'_try__pick','component':'Row','align':'center','children':['_try__before','_try__after']}", strip_none);
    strip_side(out, &before);
    strip_side(out, &after);
}

static void strip_deeds(core_buf_t *out, const blockpage_strip *strip) {
    frame_put(out, strip_ends, strip_none);
    if (strip->may_drop) frame_put(out, "'_try__drop'", strip_none);
    if (strip->may_keep) frame_put(out, strip->may_drop ? ",'_try__keep'" : "'_try__keep'", strip_none);
    frame_put(out, "]}", strip_none);
    if (strip->may_drop) frame_put(out, strip_drop, strip->number);
    if (strip->may_keep) frame_put(out, strip_keep, strip->number);
}

static void strip_words(core_buf_t *out, const char *name, core_str_t words) {
    if (words.len == 0) return;
    frame_put(out, ",{'id':'_try__~','component':'Text','juiVerbatim':true,'text':", core_str_from_cstr(name));
    frame_put_string(out, words);
    core_buf_put_char(out, '}');
}

static void strip_way_name(core_buf_t *out, uint32_t index, const char *end) {
    frame_put(out, "'_try__way", strip_none);
    core_buf_put_u64(out, index);
    frame_put(out, end, strip_none);
}

static void strip_way(core_buf_t *out, const blockpage_strip_way *way, uint32_t index) {
    bool leads = way->address.len > 0;
    frame_put(out, ",{'id':", strip_none);
    strip_way_name(out, index, leads ? "'" : "','component':'Text','juiVerbatim':true,'text':");
    if (leads) {
        frame_put(out, ",'component':'Button','variant':'borderless','child':", strip_none);
        strip_way_name(out, index, "_t'");
        strip_go(out, way->address, false);
        frame_put(out, ",{'id':", strip_none);
        strip_way_name(out, index, "_t','component':'Text','juiVerbatim':true,'juiTone':'accent','text':");
    }
    frame_put_string(out, way->title);
    core_buf_put_char(out, '}');
}

static void strip_more(core_buf_t *out, const blockpage_strip *strip) {
    frame_put(out, ",{'id':'_try__more','component':'Column','juiShown':{'@path':'/try/all'},'children':['_try__where'", strip_none);
    if (strip->warns.len > 0) frame_put(out, ",'_try__warns'", strip_none);
    frame_put(out, "]},{'id':'_try__where','component':'Row','align':'center','children':[", strip_none);
    if (strip->says.len > 0) frame_put(out, "'_try__here'", strip_none);
    for (uint32_t index = 0; index < strip->way_count; index++) {
        if (index > 0 || strip->says.len > 0) core_buf_put_char(out, ',');
        strip_way_name(out, index, "'");
    }
    frame_put(out, "]}", strip_none);
    strip_words(out, "here", strip->says);
    strip_words(out, "warns", strip->warns);
    for (uint32_t index = 0; index < strip->way_count; index++) strip_way(out, &strip->ways[index], index);
}

static const char *strip_form(uint32_t wide, uint32_t changes) {
    bool fits = changes > 0 && changes <= STRIP_TWO_FIGURES;
    if (wide >= STRIP_WIDE_FROM) return strip_wide;
    return wide < (fits ? STRIP_TWO_ROWS_FROM : STRIP_LONG_COUNT_FROM) ? strip_small : strip_phone;
}

static void strip_changes(core_buf_t *out, uint32_t changes, uint32_t wide) {
    char count_bytes[STRIP_COUNT_BYTES];
    core_buf_t count;
    CORE_BUF_START(&count, count_bytes);
    if (changes > 0) core_buf_put_u64(&count, changes);
    core_buf_put_str(&count, core_str_from_cstr(changes == 0 ? "What changes" : changes == 1 ? " change" : " changes"));
    frame_put(out, strip_what, strip_none);
    if (wide < STRIP_LONG_COUNT_FROM) frame_put(out, ",'variant':'caption','juiTone':'accent'", strip_none);
    frame_put(out, strip_count, core_buf_str(&count));
}

void blockpage_strip_parts(core_buf_t *out, const blockpage_strip *strip, uint32_t wide) {
    const char *says = strip->shows_before ? "Trying: you see what everybody has now" : "Trying: you see the new version";
    const char *why = strip->reason.len > 0 ? "'_try__lines','_try__why'" : "'_try__lines'";
    bool on_top = wide >= STRIP_WIDE_FROM;
    frame_put(out, strip_list, strip_none);
    if (on_top) frame_put(out, "'_try__rule',", strip_none);
    frame_put(out, why, strip_none);
    frame_put(out, on_top ? "]}" : ",'_try__rule']}", strip_none);
    strip_words(out, "why", strip->reason);
    frame_put(out, strip_form(wide, strip->changes), core_str_from_cstr(says));
    strip_changes(out, strip->changes, wide);
    strip_pick(out, strip);
    strip_deeds(out, strip);
    strip_more(out, strip);
}

void blockpage_strip_rows(core_buf_t *out, const blockpage_strip *strip) {
    frame_put(out, ",'try':[", strip_none);
    for (uint32_t index = 0; index < strip->line_count; index++) {
        frame_put(out, index > 0 ? ",{'text':" : "{'text':", strip_none);
        frame_put_string(out, strip->lines[index]);
        core_buf_put_char(out, '}');
    }
    core_buf_put_char(out, ']');
}
