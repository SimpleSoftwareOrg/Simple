#include "lib/view/blockpage/ways/blockpage_ways.h"

#include "lib/view/screenframe/screenframe_put.h"

static const char *const ways_shapes[2][4] = {
    {"_later", "/_/later_said", "/_/later",
     ",'children':['_later__t','_later__sign']}"
     ",{'id':'_later__sign','component':'Icon','name':'arrowForward','juiTone':'accent'}"
     ",{'id':'_later__t','component':'Text','juiVerbatim':true,'juiTone':'accent','text':{'@path':'/_/later'}}"},
    {"_earlier", "/_/earlier_said", "/_/earlier",
     ",'children':['_earlier__sign','_earlier__t']}"
     ",{'id':'_earlier__sign','component':'Icon','name':'arrowBack','juiTone':'accent'}"
     ",{'id':'_earlier__t','component':'Text','juiVerbatim':true,'juiTone':'accent','text':{'@path':'/_/earlier'}}"},
};

static const char *const ways_kids[2][2][2] = {
    {{"", "['_later_row']"}, {"['_earlier_row']", "['_earlier_row','_later_row']"}},
    {{"", "['_ways__gap','_later_row']"}, {"['_earlier_row']", "['_earlier_row','_later_row']"}},
};

static void ways_go(core_buf_t *out, core_str_t address) {
    frame_put(out, ",'action':{'event':{'name':'_go.", (core_str_t){0});
    core_buf_put_str(out, address);
    frame_put(out, "','context':{}}}}", (core_str_t){0});
}

static void ways_button(core_buf_t *out, bool is_earlier, core_str_t address, bool has_spoken) {
    const char *const *row = ways_shapes[is_earlier ? 1 : 0];
    core_str_t name = core_str_from_cstr(row[0]);
    frame_put(out, ",{'id':'~_row','component':'Column','juiRows':true,'children':['~']}", name);
    frame_put(out, ",{'id':'~','component':'Button','variant':'borderless','child':'~__in'", name);
    frame_put(out, ",'@accessibility':{'label':{'@path':'~'}}", core_str_from_cstr(has_spoken ? row[1] : row[2]));
    ways_go(out, address);
    frame_put(out, ",{'id':'~__in','component':'Row','align':'center'", name);
    frame_put(out, row[3], (core_str_t){0});
}

static void ways_box(core_buf_t *out, const blockpage_ways_foot *foot, bool has_earlier, bool has_later) {
    bool narrow = foot->wide < foot->small_below;
    bool gap = !narrow && !has_earlier;
    frame_put(out, narrow ? ",{'id':'_ways','component':'Column','children':"
                          : ",{'id':'_ways','component':'Row','justify':'spaceBetween','children':",
              (core_str_t){0});
    frame_put(out, ways_kids[gap ? 1 : 0][has_earlier ? 1 : 0][has_later ? 1 : 0], (core_str_t){0});
    frame_put(out, gap ? "},{'id':'_ways__gap','component':'Column','children':[]}" : "}", (core_str_t){0});
}

void blockpage_ways_foot_parts(core_buf_t *out, const blockpage_ways_foot *foot) {
    if (out == NULL || foot == NULL) return;
    bool has_earlier = foot->earlier_address.len > 0;
    bool has_later = foot->later_address.len > 0;
    if (!has_earlier && !has_later) return;
    ways_box(out, foot, has_earlier, has_later);
    if (has_earlier) ways_button(out, true, foot->earlier_address, foot->earlier_spoken);
    if (has_later) ways_button(out, false, foot->later_address, foot->later_spoken);
}
