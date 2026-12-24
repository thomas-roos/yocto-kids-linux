#!/bin/bash
# Write an image to a USB stick and check it. EVERYTHING on the stick is lost.
#   sudo scripts/write-usb.sh IMAGE.wic /dev/disk/by-id/usb-...
set -euo pipefail
[ $# = 2 ] || { sed -n '2,3s/^# *//p' "$0"; exit 2; }
image=$1 disk=$(readlink -f "$2")

[ -s "$image" ] || { echo "No image: $image"; exit 1; }
[ "$(lsblk -dno TYPE "$disk")" = disk ] || { echo "$disk is not a whole disk"; exit 1; }
[ "$(lsblk -dno TRAN,RM "$disk" | tr -s ' ')" = "usb 1" ] || { echo "$disk is not a USB stick"; exit 1; }
if lsblk -no MOUNTPOINTS "$disk" | grep -q .; then echo "$disk is in use, unmount it first"; exit 1; fi

lsblk -o NAME,SIZE,VENDOR,MODEL,LABEL "$disk"
read -rp "Overwrite this stick? Type yes: " answer
[ "$answer" = yes ] || exit 1

dd if="$image" of="$disk" bs=4M oflag=direct conv=fsync status=progress
blockdev --flushbufs "$disk"
echo "Checking..."
cmp -n "$(stat -Lc %s "$image")" "$image" "$disk"
echo "OK, the stick is ready. You can pull it out."
