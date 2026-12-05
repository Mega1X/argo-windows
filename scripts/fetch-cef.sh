#!/usr/bin/env bash
# Downloads a CEF binary distribution into third_party/cef, for building the
# development copy on Linux. Windows uses scripts/fetch-cef.ps1.
#
#   scripts/fetch-cef.sh                  # the newest stable CEF for linux64
#   CEF_VERSION=<cef_version> scripts/fetch-cef.sh
set -euo pipefail

platform="${CEF_PLATFORM:-linux64}"
type="${CEF_TYPE:-minimal}"
root="$(cd "$(dirname "$0")/.." && pwd)"
dest="$root/third_party/cef"
cdn="https://cef-builds.spotifycdn.com"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

curl -fsSL "$cdn/index.json" -o "$work/index.json"
read -r version name sha1 < <(python3 -I - "$work/index.json" "$platform" "$type" "${CEF_VERSION:-}" <<'PY'
import json, sys
index, platform, kind, wanted = sys.argv[1:5]
builds = json.load(open(index))[platform]["versions"]
build = next(b for b in builds if (b["cef_version"] == wanted if wanted else b["channel"] == "stable"))
f = next(f for f in build["files"] if f["type"] == kind)
print(build["cef_version"], f["name"], f["sha1"])
PY
)

if [[ -f "$dest/ARGO_CEF_VERSION" && "$(cat "$dest/ARGO_CEF_VERSION")" == "$version" ]]; then
  echo "CEF $version is already in $dest"
  exit 0
fi

echo "Downloading CEF $version"
curl -fSL "$cdn/$(python3 -I -c 'import sys, urllib.parse; print(urllib.parse.quote(sys.argv[1]))' "$name")" -o "$work/cef.tar.bz2"
echo "$sha1  $work/cef.tar.bz2" | sha1sum -c --quiet
mkdir -p "$work/unpacked"
tar -xjf "$work/cef.tar.bz2" -C "$work/unpacked"
rm -rf "$dest"
mkdir -p "$(dirname "$dest")"
mv "$work/unpacked"/cef_binary_* "$dest"
echo "$version" > "$dest/ARGO_CEF_VERSION"
echo "CEF $version is in $dest"
