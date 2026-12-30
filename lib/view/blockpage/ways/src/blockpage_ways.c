#include "lib/view/blockpage/ways/blockpage_ways.h"

#include "lib/view/screenframe/screenframe_put.h"

typedef struct ways_shape {
    const char *name;
    const char *said;
    const char *words;
    const char *inside;
} ways_shape;

static const ways_shape ways_shapes[] = {
    {"_later", "/_/later_said", "/_/later",
     ",'children':['_later__t','_later__sign']}"
     ",{'id':'_later__sign','component':'Icon','name':'arrowForward','juiTone':'accent'}"
     ",{'id':'_later__t','component':'Text','juiVerbatim':true,'juiTone':'accent','text':{'@path':'/_/later'}}"},
    {"_earlier", "/_/earlier_said", "/_/earlier",
     ",'children':['_earlier__sign','_earlier__t']}"
     ",{'id':'_earlier__sign','component':'Icon','name':'arrowBack','juiTone':'accent'}"
     ",{'id':'_earlier__t','component':'Text','juiVerbatim':true,'juiTone':'accent','text':{'@path':'/_/earlier'}}"},
};

static const char *const ways_kids[2][2] = {
    {"", "['_later_row']"},
    {"['_earlier_row']", "['_earlier_row','_later_row']"},
};

static void ways_go(core_buf_t *out, core_str_t address) {
    frame_put(out, ",'action':{'event':{'name':'_go.", (core_str_t){0});
    core_buf_put_str(out, address);
    frame_put(out, "'}}}", (core_str_t){0});
}

static void ways_button(core_buf_t *out, bool is_earlier, core_str_t address, bool has_spoken) {
    const ways_shape *shape = &ways_shapes[is_earlier ? 1 : 0];
    core_str_t name = core_str_from_cstr(shape->name);
    frame_put(out, ",{'id':'~_row','component':'Column','juiRows':true,'children':['~']}", name);
    frame_put(out, ",{'id':'~','component':'Button','variant':'borderless','child':'~__in'", name);
    frame_put(out, ",'@accessibility':{'label':{'@path':'~'}}", core_str_from_cstr(has_spoken ? shape->said : shape->words));
    ways_go(out, address);
    frame_put(out, ",{'id':'~__in','component':'Row','align':'center'", name);
    frame_put(out, shape->inside, (core_str_t){0});
}

static void ways_box(core_buf_t *out, const blockpage_ways_foot *foot, bool has_earlier, bool has_later) {
    const char *open = has_earlier ? ",{'id':'_ways','component':'Row','justify':'spaceBetween','children':"
                                   : ",{'id':'_ways','component':'Row','justify':'end','children':";
    if (foot->wide < foot->small_below) open = ",{'id':'_ways','component':'Column','children':";
    frame_put(out, open, (core_str_t){0});
    frame_put(out, ways_kids[has_earlier ? 1 : 0][has_later ? 1 : 0], (core_str_t){0});
    core_buf_put_char(out, '}');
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
