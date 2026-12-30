#!/bin/bash
# Put the page and the browser version of kids-image into a folder and a tar file for a
# release. The workflow pages.yml takes the tar file from there to GitHub Pages.
#   scripts/web.sh TAG    result: release/web and release/kids-linux-web-TAG.tar
set -euo pipefail
[ $# = 1 ] || { sed -n '2,4s/^# *//p' "$0"; exit 2; }
cd "$(dirname "$0")/.."
tag=$1 deploy=bitbake-builds/wasm32/build/tmp/deploy/images/unkernel-wasm32
image=$deploy/kids-image-unkernel-wasm32.rootfs.erofs site=release/web
if grep -q "^kids-video-files " "${image%.erofs}.manifest"; then
    echo "The image has the videos of KIDS_VIDEOS. They are private: take the line out of local.conf and build again"
    exit 1
fi

rm -rf "$site"
mkdir -p "$site"
cp -r "$deploy"/unkernel-web/{unkernel,coi-serviceworker.min.js} "$site/"
# With the checksum in its name a browser never mixes two versions
name=kids-image-$(sha256sum "$image" | cut -c1-12).erofs
cp -L "$image" "$site/$name"
size=$(($(stat -Lc %s "$image") / 1000000))
sed -e "s/@IMAGE@/$name/" -e "s/@TAG@/$tag/" -e "s/@SIZE@/$size/" web/index.html > "$site/index.html"
if grep -n '@[A-Z]*@' "$site/index.html"; then echo "Placeholder left"; exit 1; fi
# A Pages site may have 1 GB
[ "$(du -sm "$site" | cut -f1)" -lt 950 ] || { echo "Too big for GitHub Pages"; exit 1; }
tar --sort=name --owner=0 --group=0 --numeric-owner -cf "release/kids-linux-web-$tag.tar" -C "$site" .
du -sh "$site"
