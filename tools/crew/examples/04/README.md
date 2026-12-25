# An event module that answers a question: one event in, one event out

`lamp.desk` gets `lamp.asked`, looks into the state `lamp.lights` that `lamp.book` (example 03) keeps, and sends `lamp.told` with the
ticket of the question.

**Use this form** when one part needs something from another. Modules do not call each other: a question is an event, and so is
its answer. The ticket goes back unchanged, so the asker knows which question it belongs to.

**The usual mistake:** `return` when the question makes no sense. Then the asker waits for ever.
`a_question_that_nobody_can_answer_gets_an_answer` turns red. Every question gets exactly one answer, and "not known" is one.

A handler never changes a state. It reads through `lampdesk_read_lights` and sends through `lampdesk_emit_told`, both in the glue. It sees
the state from before the event that it handles.
