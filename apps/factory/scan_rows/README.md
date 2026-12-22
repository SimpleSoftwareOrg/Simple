# apps/factory/scan_rows

The process row `factory-scan` (#306): the program of `apps/factory/scan` with the model key file as a fixed first argument and two
blobs of the store, named by their hashes, from the request. `run.result` sends it in the run's harvest. Its row needs the path of
the built program, the key file of `FACTORY_MODEL_KEY_FILE` and the blob directory. With no readable key the scan exits 2 and the
run is refused.
