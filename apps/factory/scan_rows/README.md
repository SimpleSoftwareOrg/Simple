# apps/factory/scan_rows

Two process rows for one program, the one of `apps/factory/scan`. The row `factory-scan` (#306) has the model key file as a fixed first
argument and two blobs of the store, named by their hashes, from the request. `run.result` sends it in the run's harvest. Its row needs
the path of the built program, the key file of `FACTORY_MODEL_KEY_FILE` and the blob directory. With no readable key the scan exits 2
and the run is refused.

The row `factory-scan-publish` (#307) takes three blobs: the commit message, the request and the patch. `run.publish` sends it before
the first git step. A row has a fixed number of arguments, so the two calls need two rows.
