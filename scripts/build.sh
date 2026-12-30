#!/bin/bash
# Run bitbake in a build environment, without the PC going to sleep.
# Usage: scripts/build.sh qemu|unkernel|wasm32 [bitbake arguments], default: kids-image
set -eu
cd "$(dirname "$0")/.."
target=${1:?Usage: scripts/build.sh qemu|unkernel|wasm32 [bitbake arguments]}
shift
# init-build-env clears the arguments
args=("${@:-kids-image}")
set +u
. "bitbake-builds/$target/build/init-build-env" >/dev/null
exec systemd-inhibit --what=sleep --who=kids-linux --why="bitbake ${args[*]}" bitbake "${args[@]}"
