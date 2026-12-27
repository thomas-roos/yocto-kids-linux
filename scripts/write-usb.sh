#!/bin/bash
# Write an image to a USB stick and check it. EVERYTHING on the stick is lost, but --keep
# saves the settings of Kids Linux first and puts them back: Wi-Fi, keyboard, pictures,
# saved games and the browser. --no-check skips reading the stick back: faster, but a bad
# stick is not noticed.
#   sudo scripts/write-usb.sh [--keep] [--no-check] IMAGE.wic /dev/disk/by-id/usb-...
set -euo pipefail
keep='' check=1
while :; do
    case ${1:-} in
        --keep) keep=1; shift ;;
        --no-check) check=; shift ;;
        *) break ;;
    esac
done
[ $# = 2 ] || { sed -n '2,6s/^# *//p' "$0"; exit 2; }
image=$1 disk=$(readlink -f "$2")

[ -s "$image" ] || { echo "No image: $image"; exit 1; }
[ "$(lsblk -dno TYPE "$disk")" = disk ] || { echo "$disk is not a whole disk"; exit 1; }
[ "$(lsblk -dno TRAN,RM "$disk" | tr -s ' ')" = "usb 1" ] || { echo "$disk is not a USB stick"; exit 1; }
if lsblk -no MOUNTPOINTS "$disk" | grep -q .; then echo "$disk is in use, unmount it first"; exit 1; fi

lsblk -o NAME,SIZE,VENDOR,MODEL,LABEL "$disk"
if [ "$keep" ]; then question="Overwrite this stick and keep the settings?"; else
    question="Overwrite this stick, also the settings and pictures?"; fi
read -rp "$question Type yes: " answer
[ "$answer" = yes ] || exit 1

saved='' mnt=''
finish() {
    code=$?
    if [ "$mnt" ]; then
        if mountpoint -q "$mnt"; then umount "$mnt" || true; fi
        rmdir "$mnt" || true
    fi
    if [ $code != 0 ] && [ -e "$saved/complete" ]; then
        echo "FAILED. The settings are still in $saved (with the Wi-Fi password, delete it later)."
    elif [ "$saved" ]; then
        rm -rf "$saved"
    fi
}
trap finish EXIT
trap 'exit 1' INT TERM

if [ "$keep" ]; then
    # Only root can read this folder: it holds the Wi-Fi password
    saved=$(mktemp -d /var/tmp/kids-settings.XXXXXX)
    mnt=$(mktemp -d)
    mkdir "$saved/boot"
    mount -o ro "${disk}1" "$mnt"
    for file in wpa_supplicant.conf keyboard.conf; do
        if [ -e "$mnt/$file" ]; then cp "$mnt/$file" "$saved/boot/"; fi
    done
    umount "$mnt"
    mount -o ro "${disk}2" "$mnt"
    [ -d "$mnt/home/xuser" ] || { echo "This is not a stick with Kids Linux, nothing was changed"; exit 1; }
    tar -C "$mnt/home" --numeric-owner --exclude=xuser/.cache -cf "$saved/home.tar" xuser
    umount "$mnt"
    touch "$saved/complete"
    echo "Saved: $(cd "$saved/boot" && ls -x) and the home folder ($(du -h "$saved/home.tar" | cut -f1))"
fi

dd if="$image" of="$disk" bs=4M oflag=direct conv=fsync status=progress
blockdev --flushbufs "$disk"
if [ "$check" ]; then
    echo "Checking..."
    cmp -n "$(stat -Lc %s "$image")" "$image" "$disk"
fi

if [ "$keep" ]; then
    blockdev --rereadpt "$disk"
    udevadm settle
    mount "${disk}1" "$mnt"
    cp -r "$saved/boot/." "$mnt/"
    umount "$mnt"
    mount "${disk}2" "$mnt"
    tar -C "$mnt/home" --numeric-owner -xpf "$saved/home.tar"
    umount "$mnt"
    echo "The settings are back."
fi
if [ "$check" ]; then echo "OK, the stick is ready. You can pull it out."; else
    echo "The stick is written, but not checked. You can pull it out."; fi
