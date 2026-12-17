#!/usr/bin/env bash
# Pack the source that goes with a release UF2: this repository at HEAD plus the
# Arduino libraries it was built with. The firmware contains GPL code, so attach the
# result to the same GitHub release as the UF2. See THIRD_PARTY_NOTICES.md.
#
#   tools/source_bundle.sh v2.0      writes build/ericOS-v2.0-source.zip
set -euo pipefail

VERSION="${1:?usage: tools/source_bundle.sh <version>}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LIBDIR="$(arduino-cli config get directories.user)/libraries"
NAME="ericOS-$VERSION-source"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# Library folder and the version README.md pins.
LIBRARIES=("BackgroundAudio 1.4.4" "GFX_Library_for_Arduino 1.6.9" "TJpg_Decoder 1.1.0")

mkdir -p "$WORK/$NAME/libraries" "$HERE/build"
git -C "$HERE" archive HEAD -- . ':!firmware' | tar -x -C "$WORK/$NAME"
for entry in "${LIBRARIES[@]}"; do
  read -r folder want <<< "$entry"
  have="$(sed -n 's/^version=//p' "$LIBDIR/$folder/library.properties" | tr -d '\r')"
  if [[ "$have" != "$want" ]]; then
    echo "!! $folder is $have, expected $want" >&2
    exit 1
  fi
  cp -R "$LIBDIR/$folder" "$WORK/$NAME/libraries/"
done

OUT="$HERE/build/$NAME.zip"
rm -f "$OUT"
(cd "$WORK" && zip -qr -X "$OUT" "$NAME" -x '*.DS_Store' '*/.git/*')
echo "==> $OUT ($(wc -c < "$OUT" | tr -d ' ') bytes)"
