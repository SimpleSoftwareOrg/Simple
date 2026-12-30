def delete_item(items, item_id, actor):
    item = items[item_id]
    if item["owner"] != actor:
        raise PermissionError("not owner")
    del items[item_id]
