def take_until_limit(items, limit):
    kept = []
    for index, item in enumerate(items):
        if index >= limit:
            break
        kept.append(item)
    return kept
