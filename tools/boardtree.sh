#!/bin/sh
#
# Make or update a board tree for building userland for a board other
# than virt (D78).  No-MMU programs are linked at the board's fixed user
# window (machparam.h), so each board needs its own build of userland.
#
# Usage: tools/boardtree.sh board dir
#
# The tree mirrors the source tree's layout, so that its Makefiles and
# install (DESTDIR defaults to TOPSRC) work unchanged:
#  - the root filesystem directories and src/ are copied from the source
#    tree's tracked and untracked (not ignored) files; rsync keeps their
#    times, so the next run rebuilds only what changed;
#  - include, sys, tools, target.mk and cross.mk are links back to the
#    source tree, and the host tools must already be built there;
#  - board.mk sets BOARD for target.mk;
#  - the files in sys/m68k/<board>/root/ are copied over the tree, for the
#    board's own /etc files;
#  - rootfs.manifest is the source tree's without the paths listed in
#    sys/m68k/<board>/rootfs.exclude, one path prefix per line.
#
set -e

[ $# -eq 2 ] || { echo "usage: $0 board dir" >&2; exit 2; }
board=$1 dir=$2
top=$(cd "$(dirname "$0")/.." && pwd)
bdir=$top/sys/m68k/$board
[ -d "$bdir" ] || { echo "$0: no board directory $bdir" >&2; exit 1; }

mkdir -p "$dir"
dir=$(cd "$dir" && pwd)
case "$dir/" in
"$top/") echo "$0: the board tree cannot be the source tree" >&2; exit 1 ;;
esac

(cd "$top" && git ls-files -co --exclude-standard -- \
    bin etc games libexec root sbin share src u var) |
    rsync -a --ignore-missing-args --files-from=- "$top/" "$dir/"
for f in include sys tools target.mk cross.mk; do
    ln -sfn "$top/$f" "$dir/$f"
done
echo "BOARD = $board" >"$dir/board.mk.new"
cmp -s "$dir/board.mk.new" "$dir/board.mk" 2>/dev/null &&
    rm "$dir/board.mk.new" || mv "$dir/board.mk.new" "$dir/board.mk"
[ -d "$bdir/root" ] && rsync -a "$bdir/root/" "$dir/"

exclude=$bdir/rootfs.exclude
if [ -f "$exclude" ]; then
    awk -v exfile="$exclude" '
        BEGIN {
            while ((getline line < exfile) > 0)
                if (line !~ /^[ \t]*(#|$)/)
                    ex[n++] = line
        }
        # An entry starts with a type and a path; its attribute lines follow.
        /^default/ { skip = 0 }
        /^(file|dir|bdev|cdev|link|symlink) / {
            skip = 0
            for (i = 0; i < n; i++)
                if ($2 == ex[i] || index($2, ex[i] "/") == 1)
                    skip = 1
        }
        /^[ \t]*$/ || /^#/ { if (!skip) print; next }
        !skip
    ' "$top/rootfs.manifest" >"$dir/rootfs.manifest"
else
    cp "$top/rootfs.manifest" "$dir/rootfs.manifest"
fi
