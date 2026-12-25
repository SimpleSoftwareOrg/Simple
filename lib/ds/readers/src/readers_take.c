#include <stdbool.h>

#include "lib/ds/readers/readers.h"

static bool is_another_model(const readers_who *author, const readers_who *who) {
    if (who->person) return true;
    if (who->model == 0 || (author->model == 0 && !author->person)) return false;
    return author->person || who->model != author->model;
}

bool readers_may_take(const readers_task *task, const readers_who *author, const readers_who *who) {
    if (who->number == 0 || author->number == 0) return false;
    if (who->number == author->number) return false;
    if (task->role == READERS_NO_ROLE || task->role > READERS_OWNER) return false;
    if (task->role == READERS_OWNER) return who->owner && who->person;
    return !task->other_model || is_another_model(author, who);
}
