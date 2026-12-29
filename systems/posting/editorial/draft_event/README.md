# draft_event

One calendar event as Posting holds it, and what a draft needs from it. No state of its own, no events, no clock.
`drafting` keeps up to 128 of them and `posting_view` reads them.

| Function | Purpose |
|---|---|
| `drafting_apply_core`, `_name`, `_slug`, `_content`, `_tickets`, `_images` | Take one calendar fact into the event; false for a refused one, which changes nothing |
| `drafting_build` | Text, pictures and used fields of a draft, in the form of the event's route |
| `drafting_source_hash` | The hash over everything a draft is made from, the form and the time zone included |
| `draft_event_digest`, `draft_event_changed_bit` | Whether one kind of fact really has another value than before |
| `drafting_used_fields`, `drafting_event_cut_mask`, `drafting_cut_mask_for_lang`, `drafting_shown_cuts` | Which cut fields a draft uses |
| `drafting_known_cut_mask`, `drafting_known_used_fields` | The same for an approval, as far as the event knows the lengths of its texts |

The names keep the word `drafting`: the package was moved out of it, nothing else changed.
