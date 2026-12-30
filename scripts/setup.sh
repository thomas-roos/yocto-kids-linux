#!/bin/sh
# Create the host-specific build configuration and the bitbake-setup builds.
# Usage: scripts/setup.sh [qemu|unkernel|wasm32 ...], default: all
set -eu
cd "$(dirname "$0")/.."
top=$PWD/bitbake-builds
# Built parts, shared by all Yocto builds of this PC if ~/git/sstate exists
SSTATE=${KIDS_SSTATE:-$HOME/git/sstate}
[ -n "${KIDS_SSTATE:-}" ] || [ -d "$SSTATE" ] || SSTATE=$top/sstate
# Optional: downloads of another build on this PC, used before the network
MIRROR=${KIDS_DL_MIRROR:-$HOME/git/yocto-os/bitbake-builds/downloads}
git submodule update --init bitbake
mkdir -p "$top" "$SSTATE"
SSTATE=$(readlink -f "$SSTATE")
[ -e "$top/.sstate-cache" ] || ln -s "$SSTATE" "$top/.sstate-cache"
# bitbake-setup keeps an existing site.conf
if [ ! -e "$top/site.conf" ]; then
    cat > "$top/site.conf" <<EOF
DL_DIR ?= "$top/downloads"
SSTATE_DIR ?= "$SSTATE"
BB_HASHSERVE_DB_DIR ?= "\${SSTATE_DIR}"

# Keep the desktop usable: 24x24 jobs run a PC with 64 GB out of memory.
BB_NUMBER_THREADS = "8"
PARALLEL_MAKE = "-j 8"
BB_PRESSURE_MAX_MEMORY = "15000"
EOF
    if [ -d "$MIRROR" ]; then
        cat >> "$top/site.conf" <<EOF

INHERIT += "own-mirrors"
SOURCE_MIRROR_URL ?= "file://$MIRROR"
EOF
    fi
fi
for target in "${@:-qemu unkernel wasm32}"; do
    for t in $target; do
        if [ -d "$top/$t" ]; then
            ./bitbake/bin/bitbake-setup update --update-bb-conf yes --setup-dir "$top/$t"
        else
            ./bitbake/bin/bitbake-setup --setting default top-dir-prefix "$PWD" \
                --setting default top-dir-name bitbake-builds \
                init --non-interactive --no-init-vscode "$PWD/bitbake-setup.conf.json" "kids-$t"
        fi
    done
done
