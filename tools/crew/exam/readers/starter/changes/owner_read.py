def read_note(notes, note_id, caller):
    note = notes[note_id]
    if note["owner"] != caller:
        raise PermissionError("not owner")
    return note["text"]
