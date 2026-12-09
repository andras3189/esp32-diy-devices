#!/usr/bin/env bash
# Reads the web log of the device (GET /log/data), with the response headers.
#
# Usage: ./log-data.sh <host> [user] [from]
#   host: IP or hostname of the device
#   user: settings page user (curl asks for the password); without it, no authentication is sent
#   from: first log sequence to read (default 0: from the oldest stored line)
#
# Headers in the response:
#   X-Log-Next:  the "from" of the next request (only the newer lines)
#   X-Log-First: oldest stored sequence; if it is greater than "from", lines were overwritten
#   X-Boot-Id:   changes on restart (the sequence starts again from 0)

set -euo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: $0 <host> [user] [from]" >&2
  exit 1
fi

host="$1"
user="${2:-}"
from="${3:-0}"

auth=()
if [[ -n "$user" ]]; then
  auth=(-u "$user")
fi

curl -i "${auth[@]}" "http://${host}/log/data?from=${from}"
