#include "tools/design/check/src/designcheck_internal.h"

static const designcheck_said form_said[DESIGNFORM_REASONS] = {
    [DESIGNFORM_BAD_ARGUMENT] = {"bad_argument", "the file has no text to read"},
    [DESIGNFORM_BAD_SIZE] = {"bad_size", "the file is empty or larger than 65536 bytes"},
    [DESIGNFORM_BAD_BYTE] = {"bad_byte", "the line has a sign that a form does not allow"},
    [DESIGNFORM_BAD_SPACE] = {"bad_space", "the line is empty or has a space in a wrong place"},
    [DESIGNFORM_CUT] = {"cut", "the last line does not end with a line feed"},
    [DESIGNFORM_BAD_VERSION] = {"bad_version", "the first line must be: form 1"},
    [DESIGNFORM_BAD_KIND] = {"bad_kind", "there is no such kind of form"},
    [DESIGNFORM_UNKNOWN_WORD] = {"unknown_word", "the first word of the line is not known in this kind of form"},
    [DESIGNFORM_BAD_SHAPE] = {"bad_shape", "the line has too few or too many words"},
    [DESIGNFORM_BAD_NAME] = {"bad_name", "a name has only small letters, digits, _ and dots between them, at most 64 bytes"},
    [DESIGNFORM_BAD_NUMBER] = {"bad_number", "the number is not allowed here"},
    [DESIGNFORM_BAD_VALUE] = {"bad_value", "the line uses a word that is not one of the allowed answers"},
    [DESIGNFORM_BAD_FIELD] = {"bad_field", "a field is written name:type in an event and name=value in an example"},
    [DESIGNFORM_BAD_HASH] = {"bad_hash", "a hash or an ID has a wrong length or a wrong sign"},
    [DESIGNFORM_BAD_PATH] = {"bad_path", "the path is not a path inside of the repository"},
    [DESIGNFORM_BAD_TEST] = {"bad_test", "the name of the test does not begin with the number of its rule"},
    [DESIGNFORM_NO_TEXT] = {"no_text", "the text at the end of the line is missing"},
    [DESIGNFORM_TOO_MANY] = {"too_many", "the form has more of this than it may have"},
    [DESIGNFORM_TWICE] = {"twice", "the line repeats something that may stand only once"},
    [DESIGNFORM_OUT_OF_PLACE] = {"out_of_place", "the line may not stand in this place"},
    [DESIGNFORM_NO_PARENT] = {"no_parent", "the parent of this part does not stand before it"},
    [DESIGNFORM_NO_RULE] = {"no_rule", "the example belongs to a rule that this file does not have"},
    [DESIGNFORM_MISSING] = {"missing", "a line that must be there is missing in the form or in the example"},
};

static const designcheck_said fit_said[] = {
    [DESIGNFIT_NO_RULE] = {"fit_fault", "the designs do not fit together"},
    [DESIGNFIT_OWN_ANCESTOR] = {"own_ancestor", "the part @a stands above itself through this line"},
    [DESIGNFIT_EMPTY] = {"empty", "the part @a has no event that comes in or goes out"},
    [DESIGNFIT_LAST_WITH_CHILDREN] = {"last_with_children", "the part @a has a module, but other parts stand below it"},
    [DESIGNFIT_UPPER_OUTSIDE] = {"upper_outside", "the part @a touches the outside, but only a part with a module may do that"},
    [DESIGNFIT_NO_SENDER] = {"no_sender", "nobody sends the event @e that comes in here"},
    [DESIGNFIT_NO_RECEIVER] = {"no_receiver", "nobody takes the event @e that goes out here"},
    [DESIGNFIT_NO_CHILD_TAKES] = {"no_child_takes", "the event @e comes in here, but no part below @a takes it from @a"},
    [DESIGNFIT_NO_CHILD_SENDS] = {"no_child_sends", "the event @e goes out here, but no part below @a sends it to @a"},
    [DESIGNFIT_OTHER_LAYOUT] = {"other_layout", "the event @e has other fields or types here than in @p"},
    [DESIGNFIT_SECOND_SENDER] = {"second_sender", "the event @e is sent here, but @p sends it too"},
    [DESIGNFIT_RING] = {"ring", "the event @e starts itself again through this line"},
};

static const designcheck_said plan_said[] = {
    [RELPLAN_OK] = {"plan_fault", "the release lines cannot be used"},
    [RELPLAN_BAD_ARGUMENT] = {"plan_bad_argument", "the release lines cannot be read"},
    [RELPLAN_BAD_SIZE] = {"plan_bad_size", "the release lines are longer together than a plan may be"},
    [RELPLAN_CUT] = {"plan_cut", "the release line is cut off"},
    [RELPLAN_BAD_BYTE] = {"plan_bad_byte", "the release line has a sign that a plan does not allow"},
    [RELPLAN_BAD_SPACE] = {"plan_bad_space", "the release line has a space in a wrong place"},
    [RELPLAN_BAD_VERSION] = {"plan_bad_version", "the release plan has a wrong version"},
    [RELPLAN_AFTER_END] = {"plan_after_end", "there is text after the end of the release plan"},
    [RELPLAN_EMPTY] = {"plan_empty", "the release plan has no step"},
    [RELPLAN_UNKNOWN_WORD] = {"plan_unknown_word", "the release line has a word that is not known"},
    [RELPLAN_MISSING] = {"plan_missing", "a word is missing in the release line"},
    [RELPLAN_BAD_NAME] = {"plan_bad_name", "the release line has a name that is not allowed"},
    [RELPLAN_BAD_NUMBER] = {"plan_bad_number", "the release line has a number that is not allowed"},
    [RELPLAN_TWICE] = {"plan_twice", "the release line says something twice"},
    [RELPLAN_TOO_MANY] = {"plan_too_many", "the release plan has too many steps or too many figures in one step"},
    [RELPLAN_OUT_OF_PLACE] = {"plan_out_of_place", "this may not stand in this place of the release plan"},
    [RELPLAN_NO_SHARE] = {"plan_no_share", "the step for all needs a step share before it"},
    [RELPLAN_SHRINKS] = {"plan_shrinks", "a share must be larger than the share before it"},
    [RELPLAN_SECOND_PROPERTY] = {"plan_second_property", "a release plan may name only one property"},
    [RELPLAN_NOT_FOR_A_SWITCH] = {"plan_not_for_a_switch", "this is not allowed in the plan of a switch"},
    [RELPLAN_NOT_IN_A_REQUEST] = {"plan_not_in_a_request", "an analysis may not name this step, the check puts the beginning of the plan in front"},
    [RELPLAN_BAD_BEGINNING] = {"plan_bad_beginning", "the beginning of the release plan is wrong"},
    [RELPLAN_NO_PERSON] = {"plan_no_person", "the step for one person is missing"},
    [RELPLAN_NO_COPY] = {"plan_no_copy", "the step on a copy is missing"},
    [RELPLAN_NO_REASON] = {"plan_no_reason", "a step on a copy needs a reason"},
    [RELPLAN_NOT_FOR_ONE_PERSON] = {"plan_not_for_one_person", "this cannot be on for one person alone"},
    [RELPLAN_UNKNOWN_FIGURE] = {"plan_unknown_figure", "the application does not count this figure"},
};

designcheck_said designcheck_say_form(designform_reason reason) {
    bool known = reason < DESIGNFORM_REASONS && form_said[reason].rule != NULL;
    return known ? form_said[reason] : (designcheck_said){"bad_form", "the file cannot be read as a form"};
}

designcheck_said designcheck_say_fit(designfit_rule rule) {
    return fit_said[rule <= DESIGNFIT_RING ? rule : DESIGNFIT_NO_RULE];
}

designcheck_said designcheck_say_plan(relplan_reason reason) {
    return plan_said[reason <= RELPLAN_UNKNOWN_FIGURE ? reason : RELPLAN_OK];
}
