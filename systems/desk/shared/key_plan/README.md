# desk key plan

A pure helper: the key steps that type one character into the guest. `guest.input` uses it, `guest_gate` asks it which keys
belong to the layout.

`key_plan_code_point` gives at most 24 steps (key, pressed) and their count; 0 means refused. The order of choice:

1. an ASCII key of the US layout, with Shift where needed (`\n` is Shift+Enter, `\t` is Tab);
2. a key of the guest's right Alt layer, with Shift where needed: the Bulgarian letters and `– — „ « “ » … № ’ ” € £`
   (72 characters, the table of `tools/desk/test/altgr.json`);
3. Ctrl+Shift+U, the number in lowercase hex, space (the longest: 20 steps).

Refused: control characters (U+0000 to U+001F except `\n` and `\t`, U+007F to U+009F), surrogates, values above U+10FFFF.
`key_plan_decode` reads one strict UTF-8 character; `key_plan_text_count` counts the steps of a whole text and is false
when any character is refused.
