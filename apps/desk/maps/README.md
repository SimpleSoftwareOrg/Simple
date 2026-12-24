# apps/desk/maps: small maps of the desk application

Stateless helpers of `apps/desk/app`: no allocation, no I/O, no writable data.

- `desk_app_map_key`: a desk key number to the key number of `lib/drv/guestmon`; an unmapped key is refused.
- `desk_app_scale_coord`: a pixel to the monitor's `0..32767`, `pos * 32767 / (dim - 1)` for `dim` in `1..16384` and
  `pos < dim`; `0` when `dim` is `1`.
- `desk_app_secret_name_ok`: a secret's name has 1 to 64 bytes of the allowed letters.

The tests are in `apps/desk/app/tests/desk_maps_test.c`.
