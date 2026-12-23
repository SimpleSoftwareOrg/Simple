#include <string.h>

#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

const char deskplan_example_text[] =
    "deskplan local_form create 2\n"
    "host form.test.example\n"
    "host *.media.test.example\n"
    "frame_host \"player.test.example\"\n"
    "start https://form.test.example/new\n"
    "signed_in text \"Signed in as test_club\"\n"
    "control title entry \"Title\"\n"
    "control kind combo \"Category\"\n"
    "control agree radio \"Public\"\n"
    "control picture button \"Picture\"\n"
    "control publish button \"Publish\"\n"
    "control remove button \"Delete\"\n"
    "forbidden \"Delete\"\n"
    "screen form /new title kind agree publish remove\n"
    "screen live /event/\n"
    "step open form 8000\n"
    "step type title title\n"
    "step select kind \"Party\"\n"
    "step check agree\n"
    "step upload picture image_1 \"image_1.png\"\n"
    "step scroll title\n"
    "compare title title\n"
    "gate publish form 15000\n"
    "readback live title\n";

const size_t deskplan_example_len = sizeof deskplan_example_text - 1u;

const char deskplan_minimal_create[] =
    "deskplan min_form create 2\n"
    "host form.test.example\n"
    "start https://form.test.example/new\n"
    "signed_in text \"Signed in\"\n"
    "control send button \"Send\"\n"
    "screen home /new send\n"
    "step open home 0\n"
    "gate send home 0\n"
    "readback home send\n";

const size_t deskplan_minimal_create_len = sizeof deskplan_minimal_create - 1u;

const char deskplan_minimal_prepare[] =
    "deskplan pay_prep prepare 2\n"
    "host form.test.example\n"
    "start https://form.test.example/pay\n"
    "signed_in text \"Signed in\"\n"
    "control title entry \"Title\"\n"
    "control pay button \"Pay now\"\n"
    "forbidden \"Pay now\"\n"
    "screen form /pay title pay\n"
    "step open form 1000\n"
    "step type title title\n"
    "compare title title\n"
    "money total text \"Total\"\n"
    "money limit approved\n";

const size_t deskplan_minimal_prepare_len = sizeof deskplan_minimal_prepare - 1u;

const char deskplan_minimal_submit[] =
    "deskplan pay_send submit 2\n"
    "host form.test.example\n"
    "start https://form.test.example/pay\n"
    "signed_in text \"Signed in\"\n"
    "control title entry \"Title\"\n"
    "control send button \"Pay\"\n"
    "screen form /pay title send\n"
    "screen done /done\n"
    "step open form 1000\n"
    "step type title title\n"
    "compare title title\n"
    "money total text \"Total\"\n"
    "money limit approved\n"
    "gate send form 5000\n"
    "readback done title\n";

const size_t deskplan_minimal_submit_len = sizeof deskplan_minimal_submit - 1u;

const char deskplan_minimal_check_live[] =
    "deskplan chk_live check_live 2\n"
    "host form.test.example\n"
    "start https://form.test.example/event/1\n"
    "signed_in text \"Signed in\"\n"
    "control heading text \"Event\"\n"
    "screen live /event/ heading\n"
    "step open live 2000\n"
    "step scroll heading\n"
    "readback live heading\n";

const size_t deskplan_minimal_check_live_len = sizeof deskplan_minimal_check_live - 1u;

const char deskplan_minimal_check_signed[] =
    "deskplan chk_sign check_signed_in 2\n"
    "host form.test.example\n"
    "start https://form.test.example/home\n"
    "signed_in text \"Signed in\"\n"
    "control heading text \"Home\"\n"
    "screen home /home heading\n"
    "step open home 1000\n";

const size_t deskplan_minimal_check_signed_len = sizeof deskplan_minimal_check_signed - 1u;

void deskplan_put_line(core_buf_t *buf, const char *line) {
    core_buf_put_str(buf, core_str_from_cstr(line));
    core_buf_put_char(buf, '\n');
}

void deskplan_put_rep(core_buf_t *buf, char byte_val, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        core_buf_put_char(buf, byte_val);
    }
}

void deskplan_put_create_head(core_buf_t *buf) {
    deskplan_put_line(buf, "deskplan min_form create 2");
    deskplan_put_line(buf, "host form.test.example");
    deskplan_put_line(buf, "start https://form.test.example/new");
    deskplan_put_line(buf, "signed_in text \"Signed in\"");
    deskplan_put_line(buf, "control title entry \"Title\"");
    deskplan_put_line(buf, "control send button \"Send\"");
    deskplan_put_line(buf, "screen home /new title send");
}

void deskplan_put_create_tail(core_buf_t *buf) {
    deskplan_put_line(buf, "gate send home 0");
    deskplan_put_line(buf, "readback home send");
}

static bool deskplan_eq_host_list(const deskplan_host_t *left, const deskplan_host_t *right, uint8_t count) {
    for (uint8_t idx = 0; idx < count; idx++) {
        if (left[idx].len != right[idx].len || left[idx].wildcard != right[idx].wildcard ||
            memcmp(left[idx].pattern, right[idx].pattern, left[idx].len) != 0) {
            return false;
        }
    }
    return true;
}

static bool deskplan_eq_hosts(const deskplan_t *left, const deskplan_t *right) {
    return left->frame_host_count == right->frame_host_count &&
           deskplan_eq_host_list(left->hosts, right->hosts, left->host_count) &&
           deskplan_eq_host_list(left->frame_hosts, right->frame_hosts, left->frame_host_count);
}

static bool deskplan_eq_controls(const deskplan_t *left, const deskplan_t *right) {
    for (uint8_t idx = 0; idx < left->control_count; idx++) {
        const deskplan_control_t *first = &left->controls[idx];
        const deskplan_control_t *second = &right->controls[idx];
        if (first->name_len != second->name_len || first->text_len != second->text_len ||
            first->kind != second->kind || memcmp(first->name, second->name, first->name_len) != 0 ||
            memcmp(first->text, second->text, first->text_len) != 0) {
            return false;
        }
    }
    return true;
}

static bool deskplan_eq_screens(const deskplan_t *left, const deskplan_t *right) {
    for (uint8_t idx = 0; idx < left->screen_count; idx++) {
        const deskplan_screen_t *first = &left->screens[idx];
        const deskplan_screen_t *second = &right->screens[idx];
        if (first->name_len != second->name_len || first->path_len != second->path_len ||
            first->control_count != second->control_count ||
            memcmp(first->name, second->name, first->name_len) != 0 ||
            memcmp(first->path, second->path, first->path_len) != 0 ||
            memcmp(first->controls, second->controls, first->control_count) != 0) {
            return false;
        }
    }
    return true;
}

static bool deskplan_eq_steps(const deskplan_t *left, const deskplan_t *right) {
    for (uint8_t idx = 0; idx < left->step_count; idx++) {
        const deskplan_step_t *first = &left->steps[idx];
        const deskplan_step_t *second = &right->steps[idx];
        if (first->kind != second->kind || first->target != second->target || first->arg != second->arg ||
            first->wait_ms != second->wait_ms || first->text_len != second->text_len ||
            memcmp(first->text, second->text, first->text_len) != 0) {
            return false;
        }
    }
    return true;
}

static bool deskplan_eq_money(const deskplan_money_t *left, const deskplan_money_t *right) {
    if (left->present != right->present || left->kind != right->kind ||
        left->limit_approved != right->limit_approved) {
        return false;
    }
    if (left->name_len != right->name_len || left->text_len != right->text_len) {
        return false;
    }
    return memcmp(left->name, right->name, left->name_len) == 0 &&
           memcmp(left->text, right->text, left->text_len) == 0;
}

static bool deskplan_eq_tail(const deskplan_t *left, const deskplan_t *right) {
    if (!deskplan_eq_money(&left->money, &right->money)) {
        return false;
    }
    if (left->gate.present != right->gate.present || left->gate.control_index != right->gate.control_index ||
        left->gate.screen_index != right->gate.screen_index || left->gate.wait_ms != right->gate.wait_ms) {
        return false;
    }
    return memcmp(left->compares, right->compares, left->compare_count * sizeof left->compares[0]) == 0 &&
           memcmp(left->readbacks, right->readbacks, left->readback_count * sizeof left->readbacks[0]) == 0;
}

static bool deskplan_eq_forbidden(const deskplan_t *left, const deskplan_t *right) {
    for (uint8_t idx = 0; idx < left->forbidden_count; idx++) {
        const deskplan_forbidden_t *first = &left->forbidden[idx];
        const deskplan_forbidden_t *second = &right->forbidden[idx];
        if (first->text_len != second->text_len || memcmp(first->text, second->text, first->text_len) != 0) {
            return false;
        }
    }
    return true;
}

static bool deskplan_eq_counts(const deskplan_t *left, const deskplan_t *right) {
    return left->host_count == right->host_count && left->control_count == right->control_count &&
           left->forbidden_count == right->forbidden_count && left->screen_count == right->screen_count &&
           left->step_count == right->step_count && left->compare_count == right->compare_count &&
           left->readback_count == right->readback_count;
}

static bool deskplan_eq_start_signed(const deskplan_t *left, const deskplan_t *right) {
    if (left->start.scheme != right->start.scheme || left->start.host_len != right->start.host_len ||
        left->start.path_len != right->start.path_len) {
        return false;
    }
    if (memcmp(left->start.host, right->start.host, left->start.host_len) != 0 ||
        memcmp(left->start.path, right->start.path, left->start.path_len) != 0) {
        return false;
    }
    return left->signed_in.kind == right->signed_in.kind &&
           left->signed_in.text_len == right->signed_in.text_len &&
           memcmp(left->signed_in.text, right->signed_in.text, left->signed_in.text_len) == 0;
}

static bool deskplan_eq_body(const deskplan_t *left, const deskplan_t *right) {
    return deskplan_eq_start_signed(left, right) && deskplan_eq_hosts(left, right) &&
           deskplan_eq_controls(left, right) && deskplan_eq_forbidden(left, right) &&
           deskplan_eq_screens(left, right) && deskplan_eq_steps(left, right) && deskplan_eq_tail(left, right);
}

bool deskplan_test_equal(const deskplan_t *left, const deskplan_t *right) {
    if (left->format_ver != right->format_ver || left->total_wait_ms != right->total_wait_ms ||
        left->name_len != right->name_len || left->job != right->job) {
        return false;
    }
    if (memcmp(left->name, right->name, left->name_len) != 0 || !deskplan_eq_counts(left, right)) {
        return false;
    }
    return deskplan_eq_body(left, right);
}
