#!/bin/sh
# Bring Argo Proof's engine and page scripts over from an Argo checkout.
#
#   scripts/sync-proof-from-argo.sh /path/to/argo-browser
#
# The Argo checkout is only read. Its resources/argo-proof holds the Harper engine (harper/, with its licences and
# notices), editor.js and rewrite.js, which Windows runs unchanged behind bridge.js; the engine page is
# NativeWorkspace's ProofEngine/index.html. The commit goes in UPSTREAM.
set -eu
upstream=${1:?usage: scripts/sync-proof-from-argo.sh /path/to/argo-browser}
here=$(cd "$(dirname "$0")/../resources/proof" && pwd)
rm -rf "$here/harper"
cp -R "$upstream/resources/argo-proof/harper" "$here/harper"
cp "$upstream/resources/argo-proof/editor.js" "$upstream/resources/argo-proof/rewrite.js" "$here/"
cp "$upstream/NativeWorkspace/Support/ProofEngine/index.html" "$here/index.html"
git -C "$upstream" rev-parse --short HEAD > "$here/UPSTREAM"
echo "Argo Proof from $(cat "$here/UPSTREAM")"
