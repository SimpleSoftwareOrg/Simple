#!/usr/bin/env bash
# .github/ci/cache.sh start MODE | stop | log: the build cache of a CI job (docs/ci.md). Run from the root of a checkout.
#   start MODE  starts bazel-remote (pinned release, sha256-checked) on 127.0.0.1:9092 over $RUNNER_TEMP/bcache, the directory
#               actions/cache restores and saves, bounded to the size of MODE (release, san, fuzz) by bazel-remote's own LRU; writes
#               .buckconfig.local so that Buck2 runs every action on the runner, looks it up in that cache first and uploads its result
#               (toolchains//:platforms with [rbe] cache_only, gate/toolchains/platforms.bzl), with the pinned worker image
#               (.github/ci/worker-image/image.id) as [rbe] worker_image_digest: the gate puts it into every action's key, so a result
#               made in one image is never served in another. The worker image reaches the server through --network host (in-image.sh).
#               [buck2_re_client] capabilities = false: Buck2 then reads and writes blobs uncompressed (bytestream blobs/...), not as
#               compressed-blobs/zstd. The pinned Buck2's zstd stream decoder (compression-codecs 0.4.41, fixed in 0.4.42) fails with
#               "Operation made no progress ... input being empty" when the stream is slower than the decoder, about 1 large-blob
#               download in 30 on a busy runner (the clang-19 blob, 223 MB). bazel-remote still stores every blob zstd-compressed.
#   stop        stops the server so that the directory is complete before a save, and prints its size.
#   log         prints the server's warnings and errors (at most 20 lines), if any.
# Only jobs of pushes to main and of the nightly save the directory; every other job only restores it, so what one of them uploads
# dies with its runner.
set -euo pipefail
version=2.6.4
want=6a6b64666c2238ec6b49b7b29f5e41e4149de09417a0028897c9bffe40376876
dir="$RUNNER_TEMP/bcache"
bin="$RUNNER_TEMP/bazel-remote"
pidfile="$RUNNER_TEMP/bazel-remote.pid"
log="$RUNNER_TEMP/bazel-remote.log"

size() {
  echo "cache: $1: $(du -sk "$dir" | cut -f1) KiB in $(find "$dir" -type f | wc -l) files"
}

start() {
  local gigabytes
  case "$1" in
    release) gigabytes=2 ;;
    san) gigabytes=3 ;;
    fuzz) gigabytes=2 ;;
    *) echo "usage: .github/ci/cache.sh start release|san|fuzz" >&2; exit 2 ;;
  esac
  mkdir -p "$dir"
  size restored
  curl -fsSL --retry 3 --max-time 120 -o "$bin.part" "https://github.com/buchgr/bazel-remote/releases/download/v$version/bazel-remote-$version-linux-amd64"
  [ "$(sha256sum < "$bin.part" | cut -c1-64)" = "$want" ] || { echo "cache: bazel-remote $version is not the pinned sha256 $want" >&2; exit 1; }
  chmod 755 "$bin.part" && mv "$bin.part" "$bin"
  "$bin" --dir "$dir" --max_size "$gigabytes" --storage_mode zstd --grpc_address 127.0.0.1:9092 --http_address 127.0.0.1:9093 > "$log" 2>&1 &
  echo $! > "$pidfile"
  local waited=0
  until curl -fs http://127.0.0.1:9093/status > /dev/null 2>&1; do
    kill -0 "$(cat "$pidfile")" 2> /dev/null || { tail -n 20 "$log" >&2; echo "cache: bazel-remote did not start" >&2; exit 1; }
    [ "$waited" -lt 300 ] || { echo "cache: bazel-remote not ready after 300 s" >&2; exit 1; }
    sleep 1
    waited=$((waited + 1))
  done
  echo "cache: bazel-remote $version ready in $waited s, at most $gigabytes GB"
  local image
  image="$(tr -d '[:space:]' < .github/ci/worker-image/image.id)"
  [[ "$image" =~ ^sha256:[0-9a-f]{64}$ ]] || { echo "cache: no image digest in .github/ci/worker-image/image.id" >&2; exit 1; }
  cat > .buckconfig.local << EOF
[rbe]
  cache_only = true
  worker_image_digest = $image

[buck2]
  digest_algorithms = SHA256
  default_allow_cache_upload = true

[buck2_re_client]
  engine_address = grpc://127.0.0.1:9092
  action_cache_address = grpc://127.0.0.1:9092
  cas_address = grpc://127.0.0.1:9092
  tls = false
  capabilities = false
EOF
}

stop() {
  [ -f "$pidfile" ] || { echo "cache: not started" >&2; exit 1; }
  local pid waited=0
  pid="$(cat "$pidfile")"
  kill -TERM "$pid" 2> /dev/null || true
  while kill -0 "$pid" 2> /dev/null; do
    [ "$waited" -lt 120 ] || { echo "cache: bazel-remote did not stop" >&2; exit 1; }
    sleep 1
    waited=$((waited + 1))
  done
  rm -f "$pidfile"
  size stopped
}

case "${1:-}" in
  start) start "${2:-}" ;;
  stop) stop ;;
  log) [ ! -f "$log" ] || grep -i -E 'warn|error|fail' "$log" | tail -n 20 | sed 's/^/bazel-remote: /' || true ;;
  *) echo "usage: .github/ci/cache.sh start MODE | stop | log" >&2; exit 2 ;;
esac
