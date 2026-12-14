#!/bin/sh
#
# Make an AmigaOS hard disk image that boots a RetroBSD kernel (D75).
#
#   tools/mkbootdisk.sh kernel.img out.hdf [template.hdf]
#
# The template is an AmigaOS disk whose S:Startup-Sequence runs
# "C:LoadBSD sys:kernel.img"; it defaults to docs/disks/loadbsd_template.hdf.
# The template is copied to out.hdf and never changed; the kernel boot
# image (kernel.img from an A3000 kernel build) is written to the root of
# the copy as kernel.img.  Needs xdftool from amitools.
#
set -e

usage() {
    echo "usage: $0 kernel.img out.hdf [template.hdf]" >&2
    exit 2
}

[ $# -eq 2 ] || [ $# -eq 3 ] || usage
kernel=$1 out=$2
template=${3:-$(cd "$(dirname "$0")/.." && pwd)/docs/disks/loadbsd_template.hdf}

command -v xdftool >/dev/null || { echo "$0: xdftool (amitools) not found" >&2; exit 1; }
[ -f "$kernel" ] || { echo "$0: no kernel image $kernel" >&2; exit 1; }
[ -f "$template" ] || { echo "$0: no template disk $template" >&2; exit 1; }
if [ "$(realpath "$out" 2>/dev/null)" = "$(realpath "$template")" ]; then
    echo "$0: refusing to write to the template $template" >&2
    exit 1
fi

rm -f "$out"
cp "$template" "$out"
xdftool "$out" write "$kernel" kernel.img >/dev/null

# Check that the file on the disk has the kernel's size.
size=$(wc -c <"$kernel" | tr -d ' ')
if ! xdftool "$out" list 2>/dev/null | awk -v s="$size" '$1 == "kernel.img" && $2 == s { f = 1 } END { exit !f }'; then
    echo "$0: kernel.img is not on $out with $size bytes" >&2
    rm -f "$out"
    exit 1
fi
