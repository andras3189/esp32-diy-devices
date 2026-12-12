#!/usr/bin/env bash
# Copies the built documentation (site/, see build.sh) to the andras3189.github.io repository (docs/v1/), deleting the
# pages that no longer exist.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SITE_REPO="$(cd "$SCRIPT_DIR/../../.." && pwd)/andras3189.github.io"

if [[ ! -f $SCRIPT_DIR/site/en/index.html || ! -f $SCRIPT_DIR/site/hu/index.html ]]; then
  echo "The documentation is not built, run build.sh first" >&2
  exit 1
fi
if [[ ! -d $SITE_REPO/.git ]]; then
  echo "Missing repository: $SITE_REPO" >&2
  exit 1
fi

rsync -a --delete --itemize-changes "$SCRIPT_DIR/site/" "$SITE_REPO/docs/v1/"
echo "Copied to $SITE_REPO/docs/v1/"
