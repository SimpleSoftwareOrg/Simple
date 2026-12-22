# hide

Puts stars over what looks like a key or a path of the machine, before a line an agent wrote is shown. It is pure: no I/O, no allocation.
`run.tools`, `../viewlog` (the log on the screen) and `../patch_page` use it, so they hide the same words.

- `hide_step(line, place, &hide)`: how many bytes from `place` belong together, and whether they are to be hidden.
- `hide_bytes(line, place)`: how many bytes from `place` are to be hidden, or 0.
- `hide_put_line(text, line)`: the line with stars, control bytes as spaces.

Hidden are: a word of 16 bytes or more with the head of a known kind of key; a word of 32 bytes or more that mixes upper case, lower case
and digits; the value after `KEY=`, `TOKEN=`, `SECRET=` or `PASSWORD=`; an absolute path outside the container's usual roots. Stars are as
many as the bytes. It knows forms, not the key itself: a short key of an unknown form is not found.
