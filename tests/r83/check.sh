#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
for header in esp_transport esp_transport_ssl esp_transport_ws esp_crt_bundle esp_http_client esp_tls; do
  : > "$scratch/$header.h"
done
cc -std=gnu17 -Wall -Wextra -Werror -O2 -I"$scratch" -Imain -Icomponents/dmc \
  tests/r83/check.c -o "$scratch/room"
"$scratch/room"
