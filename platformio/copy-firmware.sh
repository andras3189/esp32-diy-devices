#!/usr/bin/env bash
# Copies the built firmware of the release environments to the firmware-releases repository, named after the version in
# platformio.ini. Checks that each firmware was built from the current HEAD with that version.
#
# Usage: ./copy-firmware.sh <project|all>
set -euo pipefail
source "$(dirname "$0")/release-projects.sh"
select_projects "${1:-}"

if [[ ! -d $RELEASES_REPO/.git ]]; then
  echo "Missing repository: $RELEASES_REPO" >&2
  exit 1
fi
commit="$(git -C "$PIO_DIR" rev-parse --short HEAD)"

for project in "${PROJECTS[@]}"; do
  version="$(release_version "$project")"
  expected="$(ini_value "$project" project_name) $version-$commit"
  folder="${RELEASE_DIR[$project]}"
  for mapping in ${RELEASE_ENVS[$project]}; do
    env="${mapping%%:*}"
    variant="${mapping#*:}"
    bin="$PIO_DIR/$project/.pio/build/$env/firmware.bin"
    target="$folder/$variant/$folder-$variant-v$version.bin"
    if [[ ! -f $bin ]]; then
      echo "$project/$env: not built: $bin" >&2
      exit 1
    fi
    if ! grep -q -a -F "$expected" "$bin"; then
      echo "$project/$env: the firmware is not '$expected', build it again" >&2
      exit 1
    fi
    if git -C "$RELEASES_REPO" ls-files --error-unmatch "$target" > /dev/null 2>&1; then
      echo "$project/$env: already released: $target" >&2
      exit 1
    fi
    mkdir -p "$RELEASES_REPO/$folder/$variant"
    cp "$bin" "$RELEASES_REPO/$target"
    echo "$project/$env -> $target"
  done
done
