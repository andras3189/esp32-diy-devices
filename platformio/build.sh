#!/usr/bin/env bash
# Builds every release environment of a project, or of all projects.
#
# Usage: ./build.sh <project|all>
set -euo pipefail
source "$(dirname "$0")/release-projects.sh"
select_projects "${1:-}"

if [[ -n $(git -C "$PIO_DIR" status --porcelain -- ..) ]]; then
  echo "WARNING: uncommitted changes in electronics/: the firmware version contains the HEAD commit hash, but not these changes." >&2
fi

for project in "${PROJECTS[@]}"; do
  args=()
  for mapping in ${RELEASE_ENVS[$project]}; do
    args+=(-e "${mapping%%:*}")
  done
  echo "=== $project $(ini_value "$project" firmware_version) ==="
  pio run -d "$PIO_DIR/$project" "${args[@]}"
done
