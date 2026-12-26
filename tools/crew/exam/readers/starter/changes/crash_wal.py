def append_entry(store, state, entry):
    store.flush(entry)
    state.committed = state.committed + 1
