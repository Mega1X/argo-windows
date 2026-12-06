#!/bin/sh
# Bring ArgoCore over from an Argo checkout and make it build off Apple platforms again.
#
#   core/sync-from-argo.sh /path/to/argo-browser
#
# The Argo checkout is only read. This copies Packages/ArgoCore and the two repository files its tests read,
# applies core/windows-portability.patch, and records the commit in core/UPSTREAM. If the patch no longer
# applies, fix the files by hand, then run `core/sync-from-argo.sh --record /path/to/argo-browser` to rewrite
# the patch from the difference.
set -eu

record=0
if [ "${1:-}" = "--record" ]; then record=1; shift; fi
upstream=${1:?usage: core/sync-from-argo.sh [--record] /path/to/argo-browser}
core=$(cd "$(dirname "$0")" && pwd)
files="Packages/ArgoCore resources/blocklist/filters.txt resources/blocklist/domains.txt resources/blocklist/NOTICE.txt engine/chromium/patches/cra-third-parties-wait.patch"

copy_upstream() { # $1: destination folder
    for f in $files; do
        mkdir -p "$1/$(dirname "$f")"
        rm -rf "$1/$f"
        cp -R "$upstream/$f" "$1/$f"
    done
    rm -rf "$1/Packages/ArgoCore/.build" "$1/Packages/ArgoCore/.swiftpm"
}

commit=$(git -C "$upstream" rev-parse --short HEAD)
branch=$(git -C "$upstream" rev-parse --abbrev-ref HEAD)

if [ $record = 1 ]; then
    tmp=$(mktemp -d)
    copy_upstream "$tmp/pristine"
    mkdir -p "$tmp/ported"
    for f in $files; do mkdir -p "$tmp/ported/$(dirname "$f")"; cp -R "$core/$f" "$tmp/ported/$f"; done
    rm -rf "$tmp/ported/Packages/ArgoCore/.build"
    (cd "$tmp" && git diff --no-index --no-prefix pristine ported || true) \
        | sed -E 's#^(diff --git |--- |\+\+\+ )(pristine|ported)/#\1#; s#^diff --git (\S+) (pristine|ported)/#diff --git \1 #' \
        > "$core/windows-portability.patch"
    rm -rf "$tmp"
else
    copy_upstream "$core"
    # git apply reads paths from the repository's top, so point it at core/ from there.
    if top=$(git -C "$core" rev-parse --show-toplevel 2>/dev/null); then
        prefix=$(git -C "$core" rev-parse --show-prefix)
        git -C "$top" apply -p0 --directory="${prefix%/}" "$core/windows-portability.patch"
    else
        (cd "$core" && git apply -p0 windows-portability.patch)
    fi
fi

printf 'repository: https://github.com/Cole1590/argo-browser\nbranch: %s\ncommit: %s\n' "$branch" "$commit" > "$core/UPSTREAM"
echo "ArgoCore at $commit; now run: swift test --package-path core/Packages/ArgoCore"
