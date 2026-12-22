#!/bin/sh
# Bring Argo Proof's engine and page scripts over from an Argo checkout.
#
#   scripts/sync-proof-from-argo.sh /path/to/argo-browser
#
# The Argo checkout is only read. Its resources/argo-proof holds the Harper engine (harper/, with its licences and
# notices), editor.js and rewrite.js, the writing desk (desk.*) and the instruction's rules and look (instruction.js,
# popup.css), which Windows runs unchanged behind bridge.js. The engine page, index.html, is
# Windows' own (NativeWorkspace's ProofEngine/index.html at https://argo-proof.invalid, whose JIT Chromium can allow),
# and is kept here. The commit goes in UPSTREAM.
set -eu
upstream=${1:?usage: scripts/sync-proof-from-argo.sh /path/to/argo-browser}
here=$(cd "$(dirname "$0")/../resources/proof" && pwd)
rm -rf "$here/harper"
cp -R "$upstream/resources/argo-proof/harper" "$here/harper"
for file in editor.js rewrite.js desk.html desk.css desk.js instruction.js popup.css; do
  cp "$upstream/resources/argo-proof/$file" "$here/"
done
git -C "$upstream" rev-parse --short HEAD > "$here/UPSTREAM"
echo "Argo Proof from $(cat "$here/UPSTREAM")"
