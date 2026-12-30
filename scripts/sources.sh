#!/bin/bash
# Collect the sources, patches, recipes and licenses of everything in an image that is
# already built. They have to be published next to the image: the GPL asks for it.
#   scripts/sources.sh qemu|unkernel|wasm32 IMAGE OUTPUT.tar
set -euo pipefail
[ $# = 3 ] || { sed -n '2,4s/^# *//p' "$0"; exit 2; }
cd "$(dirname "$0")/.."
target=$1 image=$2 out=$(realpath "$3") top=$PWD
deploy=$PWD/bitbake-builds/$target/build/tmp/deploy
[ -z "$(git status --porcelain)" ] || { echo "Commit first: the package has the files of the last commit"; exit 1; }

# The license manifests name every recipe in the image, and the boot files beside it
machine=$target
[ "$target" = qemu ] && machine=qemux86-64
[ "$target" = wasm32 ] && machine=unkernel-wasm32
licenses=$(find "$deploy/licenses" -maxdepth 2 -name "$image-$machine.rootfs-*" | sort | tail -n 1)
[ -n "$licenses" ] || { echo "$image is not built"; exit 1; }
mapfile -t recipes < <(sed -n 's/^RECIPE NAME: //p' "$licenses"/{license,image_license}.manifest | sort -u)
if [[ " ${recipes[*]} " == *" kids-video-files "* ]]; then
    echo "The image has the videos of KIDS_VIDEOS. They are private: take the line out of local.conf and build again"
    exit 1
fi
# On the boot partition, but in no manifest
[ "$target" = qemu ] && recipes+=(syslinux)
# The archiver has the source of gcc and libgcc in a recipe of its own
gcc=$(awk '/^PACKAGE VERSION/ {v = $3} /^RECIPE NAME: gcc-runtime$/ {print v; exit}' "$licenses/license.manifest")
[ -z "$gcc" ] || recipes+=("gcc-source-$gcc")

scripts/build.sh "$target" -R "$PWD/conf/sources.conf" -c deploy_archives "${recipes[@]}"

work=$(mktemp -d -p "$(dirname "$out")")
trap 'rm -rf "$work"' EXIT
name=$(basename "$out" .tar)
mkdir -p "$work/$name/sources" "$work/$name/licenses"
missing=
for recipe in "${recipes[@]}"; do
    # Folders are named <recipe>-<version>-<revision>
    found=$(find "$deploy/sources" -mindepth 2 -maxdepth 2 -type d -name "$recipe-[0-9]*" -o \
        -mindepth 2 -maxdepth 2 -type d -name "$recipe-r[0-9]*" | sort | tail -n 1)
    if [ -n "$found" ]; then
        cp -rl "$found" "$work/$name/sources/"
    else
        missing+=" $recipe"
    fi
    for dir in "$deploy"/licenses/*/"$recipe"; do
        if [ -d "$dir" ]; then cp -r "$dir" "$work/$name/licenses/"; fi
    done
done

# The browser kernel has a ready-made busybox of Alpine Linux in it. The package names the
# commit it was built from: get the source, the patches and the build script of that commit.
while read -r apk; do
    info=$(tar -xzOf "$apk" .PKGINFO 2> /dev/null || true)
    commit=$(sed -n 's/^commit = //p' <<< "$info") origin=$(sed -n 's/^origin = //p' <<< "$info")
    version=$(sed -n 's/^pkgver = \(.*\)-r[0-9]*$/\1/p' <<< "$info")
    [ "$origin" = busybox ] || { echo "Unknown ready-made package: $apk"; exit 1; }
    git init -q "$work/aports"
    git -C "$work/aports" fetch -q --depth 1 --filter=blob:none https://github.com/alpinelinux/aports "$commit"
    dir=$work/$name/sources/alpine-$origin-$version
    mkdir "$dir"
    git -C "$work/aports" -c remote.origin.url=https://github.com/alpinelinux/aports \
        -c remote.origin.promisor=true archive "$commit" "main/$origin" | tar -x -C "$dir" --strip-components=2
    file=$origin-$version.tar.bz2
    curl -fsSL --retry 3 -o "$dir/$file" "https://busybox.net/downloads/$file" ||
        curl -fsSL --retry 3 -o "$dir/$file" "https://downloads.yoctoproject.org/mirror/sources/$file"
    (cd "$dir" && grep -E "^[0-9a-f]{128}  $file\$" APKBUILD | sha512sum -c -)
done < <(find "$work/$name/sources" -name '*.apk')

cp "$licenses"/*.manifest "$work/$name/"
git archive --prefix=yocto-kids-linux/ HEAD | tar -x -C "$work/$name"
cat > "$work/$name/README" <<EOF
Sources of $image for $target, built from commit
$(git -C "$top" rev-parse HEAD)
of https://github.com/thomas-roos/yocto-kids-linux

sources/           for each recipe: the original source, our patches and the recipe
licenses/          the license texts
*.manifest         which package has which license
yocto-kids-linux/  how to build it. bitbake-setup.conf.json has the exact revisions of
                   the other layers

Without a source here:$missing
EOF
tar --sort=name --owner=0 --group=0 --numeric-owner -cf "$out" -C "$work" "$name"
echo "Without a source:${missing:- none}"
ls -l "$out"
