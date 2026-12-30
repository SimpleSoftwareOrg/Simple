# stopped_words

The step of a post or a change that waits because its channel is disabled, stopped, switched off or paused, or because the
bot takes no call: what brings it out, and what to do when it is too late for it. `posting_facts` reads the facts and puts
these words into the row of `waiting`. No state, no I/O, no clock. The rows are tested in `../../system/tests` and
`../posting_view/tests`.
