#!/bin/sh
# Entry point of the RetroBSD runtime image: boot the bundled kernel and
# disk image in QEMU (virt, 68030) on the terminal.
#
# Usage: retrobsd [-m MEM]
#   -m MEM  guest RAM (default 16M)
#
# Login as root with an empty password. Quit QEMU with Ctrl-A x.
# Each run boots a fresh copy of the disk image; changes are discarded.
set -e

mem=16M
while getopts m: opt; do
    case $opt in
    m) mem=$OPTARG ;;
    *) sed -n '5,6s/^# \{0,1\}//p' "$0"; exit 2 ;;
    esac
done

# Unpack the image sparse and grow it to cover all partitions, as
# boot-retrobsd.sh does.
disk=$(mktemp /tmp/retrobsd.XXXXXX.img)
gzip -dc /opt/retrobsd/sdcard.img.gz | dd of="$disk" bs=64k conv=sparse status=none
truncate -s 220M "$disk"

echo "== booting; login: root (no password); quit: Ctrl-A x"
exec qemu-system-m68k -M virt -cpu m68030 -m "$mem" \
    -kernel /opt/retrobsd/unix.elf -nographic -serial mon:stdio \
    -drive file="$disk",if=none,format=raw,id=hd0 \
    -device virtio-blk-device,drive=hd0
