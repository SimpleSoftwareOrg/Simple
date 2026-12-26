# hide

Puts stars over what looks like a key or a path of the machine, before a line an agent wrote is shown. It is pure: no I/O, no allocation.
`run.tools`, `../viewlog` (the log on the screen) and `../patch_page` use it, so they hide the same words.

- `hide_step(line, place, &hide)`: how many bytes from `place` belong together, and whether they are to be hidden.
- `hide_bytes(line, place)`: how many bytes from `place` are to be hidden, or 0.
- `hide_put_line(text, line)`: the line with stars, control bytes as spaces.

Hidden are: a word of 16 bytes or more with the head of a known kind of key; a word of 32 bytes or more that mixes upper case, lower case
and digits; the value after `KEY=`, `TOKEN=`, `SECRET=` or `PASSWORD=`, also in quotes or after up to four spaces; the quoted value of
a quoted name that ends in `token`, `secret` or `password`, in any case, as in `"token": "..."`, and of one that ends in `key` when
the value is 16 bytes or more (shorter ones are key names and the like); an absolute path outside the
container's usual roots, also after a curly quote. After two slashes, which also begin a build target, and after two stars, which also
stand in a file pattern, a path is hidden only when it begins with a folder of a machine (`home`, `root`, `data`, `srv`, `var`, `mnt`,
`media`, `run`, `Users`). A value in quotes is hidden up to the closing quote, also when the quotes stand behind a backslash. A path
after two slashes needs a further slash after that folder. Stars are as
many as the bytes. It knows forms, not the key itself: a short key of an unknown form is not found.
