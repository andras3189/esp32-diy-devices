#!/usr/bin/env bash
# Tags HEAD with the release version in platformio.ini (electronics/<tag name>/v<version>), for a project or all projects.
# HEAD must be the commit the released firmware was built from.
#
# Usage: ./create-git-tag.sh <project|all>
set -euo pipefail
source "$(dirname "$0")/release-projects.sh"
select_projects "${1:-}"

tags=()
for project in "${PROJECTS[@]}"; do
  version="$(release_version "$project")"
  tag="electronics/${TAG_NAME[$project]}/v$version"
  if git -C "$PIO_DIR" rev-parse -q --verify "refs/tags/$tag" > /dev/null; then
    echo "Tag already exists: $tag" >&2
    exit 1
  fi
  git -C "$PIO_DIR" tag -a "$tag" -m "${TAG_TITLE[$project]} v$version firmware"
  echo "Created tag: $tag"
  tags+=("$tag")
done

echo "Push the tags: git push origin ${tags[*]}"
