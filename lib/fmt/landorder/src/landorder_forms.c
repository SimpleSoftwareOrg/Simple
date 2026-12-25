#include "lib/fmt/landorder/src/landorder_forms.h"

#define LANDORDER_COUNT(list) (sizeof(list) / sizeof((list)[0]))

static const char *const make_words[] = {"trees", "commits", "taking-back"};
static const char *const moves_words[] = {"latest", "good"};
static const char *const because_words[] = {"unsteady", "owed-by-landing", "owed-by-change"};
static const char *const kind_words[] = {"reader", "break", "protected-file", "taken-back-by-rule", "read-after"};
static const char *const class_words[] = {"none", "repair-latest", "repair-production"};
static const char *const built_on_words[] = {"not-known", "nothing", "same-folders", "folders-that-use-them"};
static const char *const layout_words[] = {"not-known", "no", "yes"};
static const char *const protected_words[] = {"not-known", "nobody", "two-readers", "owner", "judge-alone"};
static const char *const fitted_words[] = {"fits", "conflict-with-latest", "conflict-with-change", "make-again", "refused", "not-here"};
static const char *const moved_words[] = {"moved", "was-done", "not-done", "moved-by-other", "refused", "stop-the-line", "not-here"};
static const char *const copied_words[] = {"done", "was-done", "moved-there", "refused-there", "not-reached", "refused"};
static const char *const not_agreed_words[] = {"reader", "owner", "stopped"};

static const landorder_field fit_fields[] = {
    {"repository", offsetof(landorder_fit, repository), LANDORDER_PLACE_BYTES, LANDORDER_AS_NAME, NULL},
    {"latest", offsetof(landorder_fit, latest), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"make", offsetof(landorder_fit, make), LANDORDER_COUNT(make_words), LANDORDER_AS_WORD, make_words},
    {"landing", offsetof(landorder_fit, landing), 0, LANDORDER_AS_NUMBER, NULL},
    {"time", offsetof(landorder_fit, time), 0, LANDORDER_AS_LARGE, NULL},
    {"question", offsetof(landorder_fit, question), LANDORDER_DIGEST_BYTES, LANDORDER_AS_HEX, NULL},
    {"undoes", offsetof(landorder_fit, undoes), 0, LANDORDER_AS_NUMBER, NULL},
    {"changes", offsetof(landorder_fit, changes), LANDORDER_CHANGES, LANDORDER_AS_COUNT, NULL},
};

static const landorder_field change_fields[] = {
    {"change", offsetof(landorder_change, change), 0, LANDORDER_AS_CHANGE, NULL},
    {"commit", offsetof(landorder_change, commit), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"author", offsetof(landorder_change, author), LANDORDER_NAME_BYTES, LANDORDER_AS_TEXT, NULL},
    {"message", offsetof(landorder_change, message), LANDORDER_MESSAGE_BYTES, LANDORDER_AS_BLOCK, NULL},
};

static const landorder_field move_fields[] = {
    {"repository", offsetof(landorder_move, repository), LANDORDER_PLACE_BYTES, LANDORDER_AS_NAME, NULL},
    {"moves", offsetof(landorder_move, moves), LANDORDER_COUNT(moves_words), LANDORDER_AS_WORD, moves_words},
    {"old", offsetof(landorder_move, old), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"new", offsetof(landorder_move, new), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"writer", offsetof(landorder_move, writer), 0, LANDORDER_AS_LARGE, NULL},
    {"question", offsetof(landorder_move, question), LANDORDER_QUESTION_BYTES, LANDORDER_AS_BLOCK, NULL},
    {"order", offsetof(landorder_move, order), LANDORDER_BYTES, LANDORDER_AS_BLOCK, NULL},
    {"answer", offsetof(landorder_move, answer), LANDORDER_BYTES, LANDORDER_AS_BLOCK, NULL},
    {"reds", offsetof(landorder_move, reds), LANDORDER_REDS, LANDORDER_AS_COUNT, NULL},
    {"agreements", offsetof(landorder_move, agreements), LANDORDER_AGREEMENTS, LANDORDER_AS_COUNT, NULL},
};

static const landorder_field red_fields[] = {
    {"red", offsetof(landorder_red, red), LANDORDER_RED_BYTES, LANDORDER_AS_NAME, NULL},
    {"because", offsetof(landorder_red, because), LANDORDER_COUNT(because_words), LANDORDER_AS_WORD, because_words},
    {"proof", offsetof(landorder_red, proof), 0, LANDORDER_AS_NUMBER, NULL},
};

static const landorder_field agreement_fields[] = {
    {"agreement", offsetof(landorder_agreement, agreement), 0, LANDORDER_AS_CHANGE, NULL},
    {"commit", offsetof(landorder_agreement, commit), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"who", offsetof(landorder_agreement, who), 0, LANDORDER_AS_NUMBER, NULL},
    {"kind", offsetof(landorder_agreement, kind), LANDORDER_COUNT(kind_words), LANDORDER_AS_WORD, kind_words},
    {"class", offsetof(landorder_agreement, class), LANDORDER_COUNT(class_words), LANDORDER_AS_WORD, class_words},
    {"settled", offsetof(landorder_agreement, settled), 0, LANDORDER_AS_LARGE, NULL},
    {"cluster", offsetof(landorder_agreement, cluster), 0, LANDORDER_AS_NUMBER, NULL},
    {"epoch", offsetof(landorder_agreement, epoch), 0, LANDORDER_AS_NUMBER, NULL},
    {"run", offsetof(landorder_agreement, run), 0, LANDORDER_AS_LARGE, NULL},
    {"run-cluster", offsetof(landorder_agreement, run_cluster), 0, LANDORDER_AS_NUMBER, NULL},
    {"run-epoch", offsetof(landorder_agreement, run_epoch), 0, LANDORDER_AS_NUMBER, NULL},
    {"undoes", offsetof(landorder_agreement, undoes), 0, LANDORDER_AS_NUMBER, NULL},
    {"folders", offsetof(landorder_agreement, folders), LANDORDER_FOLDERS, LANDORDER_AS_COUNT, NULL},
};

static const landorder_field folder_fields[] = {
    {"folder", offsetof(landorder_folder, folder), LANDORDER_NAME_BYTES, LANDORDER_AS_NAME, NULL},
};

static const landorder_field copy_fields[] = {
    {"repository", offsetof(landorder_copy, repository), LANDORDER_PLACE_BYTES, LANDORDER_AS_NAME, NULL},
    {"place", offsetof(landorder_copy, place), LANDORDER_PLACE_BYTES, LANDORDER_AS_NAME, NULL},
    {"name", offsetof(landorder_copy, name), LANDORDER_NAME_BYTES, LANDORDER_AS_NAME, NULL},
    {"old", offsetof(landorder_copy, old), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"new", offsetof(landorder_copy, new), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"key", offsetof(landorder_copy, key), LANDORDER_PLACE_BYTES, LANDORDER_AS_TEXT, NULL},
};

static const landorder_field fitted_fields[] = {
    {"order", offsetof(landorder_fitted, order), LANDORDER_DIGEST_BYTES, LANDORDER_AS_HEX, NULL},
    {"result", offsetof(landorder_fitted, result), LANDORDER_COUNT(fitted_words), LANDORDER_AS_WORD, fitted_words},
    {"with", offsetof(landorder_fitted, with), 0, LANDORDER_AS_CHANGE, NULL},
    {"why", offsetof(landorder_fitted, why), LANDORDER_WHY_BYTES, LANDORDER_AS_TEXT, NULL},
    {"steps", offsetof(landorder_fitted, steps), LANDORDER_CHANGES, LANDORDER_AS_COUNT, NULL},
    {"found", offsetof(landorder_fitted, found), 0, LANDORDER_AS_NUMBER, NULL},
    {"paths", offsetof(landorder_fitted, paths), LANDORDER_PATHS, LANDORDER_AS_COUNT, NULL},
    {"targets", offsetof(landorder_fitted, targets), LANDORDER_TARGETS, LANDORDER_AS_COUNT, NULL},
};

static const landorder_field step_fields[] = {
    {"tree", offsetof(landorder_step, tree), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"made", offsetof(landorder_step, made), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"built-on", offsetof(landorder_step, built_on), LANDORDER_COUNT(built_on_words), LANDORDER_AS_WORD, built_on_words},
    {"built-on-landing", offsetof(landorder_step, built_on_landing), 0, LANDORDER_AS_NUMBER, NULL},
    {"layout", offsetof(landorder_step, layout), LANDORDER_COUNT(layout_words), LANDORDER_AS_WORD, layout_words},
    {"protected", offsetof(landorder_step, protected), LANDORDER_COUNT(protected_words), LANDORDER_AS_WORD, protected_words},
    {"folders", offsetof(landorder_step, folders), LANDORDER_FOLDERS, LANDORDER_AS_COUNT, NULL},
};

static const landorder_field path_fields[] = {
    {"path", offsetof(landorder_path, path), LANDORDER_PATH_BYTES, LANDORDER_AS_NAME, NULL},
};

static const landorder_field target_fields[] = {
    {"target", offsetof(landorder_target, target), LANDORDER_NAME_BYTES, LANDORDER_AS_NAME, NULL},
};

static const landorder_field moved_fields[] = {
    {"order", offsetof(landorder_moved, order), LANDORDER_DIGEST_BYTES, LANDORDER_AS_HEX, NULL},
    {"result", offsetof(landorder_moved, result), LANDORDER_COUNT(moved_words), LANDORDER_AS_WORD, moved_words},
    {"commit", offsetof(landorder_moved, commit), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"landing", offsetof(landorder_moved, landing), 0, LANDORDER_AS_NUMBER, NULL},
    {"why", offsetof(landorder_moved, why), LANDORDER_WHY_BYTES, LANDORDER_AS_TEXT, NULL},
};

static const landorder_field copied_fields[] = {
    {"order", offsetof(landorder_copied, order), LANDORDER_DIGEST_BYTES, LANDORDER_AS_HEX, NULL},
    {"result", offsetof(landorder_copied, result), LANDORDER_COUNT(copied_words), LANDORDER_AS_WORD, copied_words},
    {"commit", offsetof(landorder_copied, commit), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"why", offsetof(landorder_copied, why), LANDORDER_WHY_BYTES, LANDORDER_AS_TEXT, NULL},
};

static const landorder_field not_agreed_fields[] = {
    {"change", offsetof(landorder_not_agreed, change), 0, LANDORDER_AS_CHANGE, NULL},
    {"commit", offsetof(landorder_not_agreed, commit), LANDORDER_ID_BYTES, LANDORDER_AS_HEX, NULL},
    {"who", offsetof(landorder_not_agreed, who), 0, LANDORDER_AS_NUMBER, NULL},
    {"why", offsetof(landorder_not_agreed, why), LANDORDER_COUNT(not_agreed_words), LANDORDER_AS_WORD, not_agreed_words},
    {"settled", offsetof(landorder_not_agreed, settled), 0, LANDORDER_AS_LARGE, NULL},
    {"cluster", offsetof(landorder_not_agreed, cluster), 0, LANDORDER_AS_NUMBER, NULL},
    {"epoch", offsetof(landorder_not_agreed, epoch), 0, LANDORDER_AS_NUMBER, NULL},
    {"run", offsetof(landorder_not_agreed, run), 0, LANDORDER_AS_LARGE, NULL},
    {"run-cluster", offsetof(landorder_not_agreed, run_cluster), 0, LANDORDER_AS_NUMBER, NULL},
    {"run-epoch", offsetof(landorder_not_agreed, run_epoch), 0, LANDORDER_AS_NUMBER, NULL},
};

static const landorder_part fit_parts[] = {
    {fit_fields, LANDORDER_COUNT(fit_fields), 0, 0, 0, LANDORDER_ONCE},
    {change_fields, LANDORDER_COUNT(change_fields), offsetof(landorder_fit, change),
     offsetof(landorder_fit, changes), sizeof(landorder_change), LANDORDER_ROWS},
};

static const landorder_part move_parts[] = {
    {move_fields, LANDORDER_COUNT(move_fields), 0, 0, 0, LANDORDER_ONCE},
    {red_fields, LANDORDER_COUNT(red_fields), offsetof(landorder_move, red),
     offsetof(landorder_move, reds), sizeof(landorder_red), LANDORDER_ROWS},
    {agreement_fields, LANDORDER_COUNT(agreement_fields), offsetof(landorder_move, agreement),
     offsetof(landorder_move, agreements), sizeof(landorder_agreement), LANDORDER_ROWS},
    {folder_fields, LANDORDER_COUNT(folder_fields), offsetof(landorder_agreement, folder),
     offsetof(landorder_agreement, folders), sizeof(landorder_folder), LANDORDER_INSIDE},
};

static const landorder_part agreement_parts[] = {
    {agreement_fields, LANDORDER_COUNT(agreement_fields), 0, 0, 0, LANDORDER_ONCE},
    {folder_fields, LANDORDER_COUNT(folder_fields), offsetof(landorder_agreement, folder),
     offsetof(landorder_agreement, folders), sizeof(landorder_folder), LANDORDER_ROWS},
};

static const landorder_part copy_parts[] = {
    {copy_fields, LANDORDER_COUNT(copy_fields), 0, 0, 0, LANDORDER_ONCE},
};

static const landorder_part fitted_parts[] = {
    {fitted_fields, LANDORDER_COUNT(fitted_fields), 0, 0, 0, LANDORDER_ONCE},
    {step_fields, LANDORDER_COUNT(step_fields), offsetof(landorder_fitted, step),
     offsetof(landorder_fitted, steps), sizeof(landorder_step), LANDORDER_ROWS},
    {folder_fields, LANDORDER_COUNT(folder_fields), offsetof(landorder_step, folder),
     offsetof(landorder_step, folders), sizeof(landorder_folder), LANDORDER_INSIDE},
    {path_fields, LANDORDER_COUNT(path_fields), offsetof(landorder_fitted, path),
     offsetof(landorder_fitted, paths), sizeof(landorder_path), LANDORDER_ROWS},
    {target_fields, LANDORDER_COUNT(target_fields), offsetof(landorder_fitted, target),
     offsetof(landorder_fitted, targets), sizeof(landorder_target), LANDORDER_ROWS},
};

static const landorder_part moved_parts[] = {
    {moved_fields, LANDORDER_COUNT(moved_fields), 0, 0, 0, LANDORDER_ONCE},
};

static const landorder_part copied_parts[] = {
    {copied_fields, LANDORDER_COUNT(copied_fields), 0, 0, 0, LANDORDER_ONCE},
};

static const landorder_part not_agreed_parts[] = {
    {not_agreed_fields, LANDORDER_COUNT(not_agreed_fields), 0, 0, 0, LANDORDER_ONCE},
};

static const landorder_shape shapes[] = {
    {"landorder fit 1\n", offsetof(landorder, content.fit), fit_parts, LANDORDER_COUNT(fit_parts)},
    {"landorder move 1\n", offsetof(landorder, content.move), move_parts, LANDORDER_COUNT(move_parts)},
    {"landorder agreement 1\n", offsetof(landorder, content.agreement), agreement_parts, LANDORDER_COUNT(agreement_parts)},
    {"landorder copy 1\n", offsetof(landorder, content.copy), copy_parts, LANDORDER_COUNT(copy_parts)},
    {"landorder fitted 1\n", offsetof(landorder, content.fitted), fitted_parts, LANDORDER_COUNT(fitted_parts)},
    {"landorder moved 1\n", offsetof(landorder, content.moved), moved_parts, LANDORDER_COUNT(moved_parts)},
    {"landorder copied 1\n", offsetof(landorder, content.copied), copied_parts, LANDORDER_COUNT(copied_parts)},
    {"landorder not-agreed 1\n", offsetof(landorder, content.not_agreed), not_agreed_parts, LANDORDER_COUNT(not_agreed_parts)},
};

const landorder_shape *landorder_shape_of(landorder_form form) {
    return form >= LANDORDER_FORM_FIT && form <= LANDORDER_FORM_NOT_AGREED ? &shapes[form - LANDORDER_FORM_FIT] : NULL;
}
