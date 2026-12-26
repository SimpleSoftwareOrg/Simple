def rename_record(records, record_id, user, title):
    record = records[record_id]
    if record["owner"] != user:
        raise PermissionError("not owner")
    record["title"] = title
