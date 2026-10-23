#!/usr/bin/env bash

if [ $# -lt 1 ]; then
    echo "Usage: $0 <version> (e.g. v1.1.0 or 1.1.0)"
    exit 1
fi

VERSION="$1"

# Strip leading 'v' if present to prevent double 'v' in tag name
VERSION="${VERSION#v}"

TAG="electronics/audio-player/v${VERSION}"

git tag -a "$TAG" -m "Audio player v${VERSION} firmware"

echo "Created tag: $TAG"
echo "Run command to push tag: git push origin --tags"
