def checkpoint(writer, pending):
    writer.save(list(pending))
    pending.clear()
