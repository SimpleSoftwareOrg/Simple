#include "systems/factory_crew/talk/catalog/crew_said.h"

static bool question_holds(const crew_talk_said *said) {
    if (said->choices < CREW_TALK_CHOICES_LEAST || said->choices > CREW_TALK_CHOICES_MOST) return false;
    if (said->default_choice == 0 || said->default_choice > said->choices) return false;
    return said->until_us > 0 && said->can_undo != CREW_TALK_UNDO_NOT_ASKED;
}

static bool asks_nothing(const crew_talk_said *said) {
    return said->choices == 0 && said->default_choice == 0 && said->until_us == 0 &&
           said->can_undo == CREW_TALK_UNDO_NOT_ASKED;
}

bool crew_talk_said_holds(const crew_talk_said *said) {
    if (said->kind == CREW_TALK_QUESTION) return question_holds(said);
    return asks_nothing(said) && (said->kind != CREW_TALK_ANSWER || said->about > 0);
}
