#!/bin/sh
# Download the hardware manuals indexed in README.md into pdf/ (not in git:
# they may not be redistributed, D57) and make a searchable text copy of
# each with pdftotext. With AMIGA_DEVCD set to a mounted Amiga Developer CD
# v2.1, also copy its Amiga Hardware Reference Manual into amiga-hrm/.
#
# Usage: [AMIGA_DEVCD=/mnt] docs/hardware/fetch.sh
#
# Needs wget (NXP refuses curl) and, for the text copies, pdftotext
# (Debian: poppler-utils).
set -e

top=$(cd "$(dirname "$0")" && pwd)
dir=$top/pdf
mkdir -p "$dir"

# name  sha256 (as verified, D57)  url, or - for a manual that is not
# public: place it in pdf/ by hand (D59)
manuals="
MC68030UM 07a676828a5e476b96f24a8b963fd06b79b5860dac35166a182205ecbb9c7f95 https://www.nxp.com/docs/en/reference-manual/MC68030UM.pdf
MC68000UM 89b690b1923f8a3cff508567090bcab0bcd07511c2deff8ffa393a08efda18e1 https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf
M68000PRM 06e4864b78da0e815054cead9326b7ec9914661f240fd39a455f2061ff47c4e8 https://www.nxp.com/docs/en/reference-manual/M68000PRM.pdf
MC68881UM bb8cbc5262212a431ecb56fd4e5ba6334ecdc5f5ff996bedd729180c91700f2c https://www.nxp.com/docs/en/reference-manual/MC68881UM.pdf
WD_WD33C93A 6c516f78b5fa649785a1b39f43eef0b098960f627ef982eacec62b5cd57e0beb https://ardent-tool.com/datasheets/WD_WD33C93A.pdf
WD_WD33C93B 2220f6720c03bd8d00fae13b112cf1e2ece24ca6cb281d94446fd9faf7bf9530 https://ardent-tool.com/datasheets/WD_WD33C93B.pdf
Gayle_Gate_Array_Specifications 0bb15565e52c35eecac29ae496f0aa4845d890ef13fc243abd49201cb3ec8ddb https://archive.org/download/gayle-gate-array-specifications/Gayle_Gate_Array_Specifications.pdf
gayle 0c3474507c4e6191f46fa242693b7e10c0e3631fc2d58ec283bdcf96b6bc39d3 -
390540-02_Gary_specification d6785fe57b7874206e0c52dccd6a54682393e67bf58c4716f08d87f004ff0b91 https://megaburken.net/~patrik/A3000/390540-02_Gary_specification.pdf
390541-0x_Ramsey_specification fecdaee4de37cc2a17f1a14b5f3747ad6255c724d8a1d277e442201b5813b001 https://megaburken.net/~patrik/A3000/390541-0x_Ramsey_specification.pdf
"

echo "$manuals" | while read -r name sum url; do
    [ -n "$name" ] || continue
    pdf=$dir/$name.pdf
    if [ ! -f "$pdf" ] && [ "$url" = - ]; then
        echo "== $name: not public, skipped (place it at $pdf)"
        continue
    fi
    if [ ! -f "$pdf" ]; then
        echo "== $name: downloading"
        wget -q -O "$pdf.tmp" "$url"
        mv "$pdf.tmp" "$pdf"
    fi
    if [ "$(sha256sum "$pdf" | cut -d' ' -f1)" != "$sum" ]; then
        echo "warning: $name.pdf differs from the verified copy" >&2
    fi
    if command -v pdftotext >/dev/null && [ ! -f "$dir/$name.txt" ]; then
        pdftotext -layout "$pdf" "$dir/$name.txt"
    fi
    echo "== $name: $pdf"
done

# AG2HTML pages (the Developer CD's manuals) as text: each page under a
# "==== nodeXXXX: title" line.
ag2txt() {
    for f in "$@"; do
        echo "==== $(basename "$f" .html): $(sed -n \
            's|.*<title>\(Amiga&#174; [^:]*: \)\{0,1\}\(.*\)</title>.*|\2|p' "$f")"
        sed -n '/BODY=START/,/BODY=END/p' "$f" | sed 's/<[^>]*>//g'
    done | sed -e 's/&#034;/"/g; s/&#060;/</g; s/&#062;/>/g; s/&#174;/(R)/g' \
        -e 's/&#145;/‘/g; s/&#177;/±/g; s/&#183;/·/g' -e 's/&#038;/\&/g'
}

# From a mounted Amiga Developer CD v2.1 (D58): the Hardware Reference
# Manual into amiga-hrm/, and the Rigid Disk Block material into amiga-rdb/.
if [ -n "$AMIGA_DEVCD" ]; then
    src=$AMIGA_DEVCD/Reference/HTML
    ndk=$AMIGA_DEVCD/NDK/NDK_3.5/Include/include_h
    for f in "$src/Hardware_Manual.html" "$ndk/devices/hardblocks.h" \
        "$AMIGA_DEVCD/NDK/NDK_1.3/Read-Me1.3/HardBlocks"; do
        if [ ! -f "$f" ]; then
            echo "error: no $f" >&2
            exit 1
        fi
    done

    hrm=$top/amiga-hrm
    mkdir -p "$hrm"
    cp -R "$src/Hardware_Manual.html" "$src/Hardware_Manual_guide" \
        "$src/images" "$hrm/"
    ag2txt "$hrm"/Hardware_Manual_guide/node*.html >"$hrm/Hardware_Manual.txt"
    echo "== Amiga HRM: $hrm/Hardware_Manual.html"

    # RKM Devices 11: RigidDiskBlock (nodes 79-7B) and Amiga BootStrap (7C-7E)
    rdb=$top/amiga-rdb
    mkdir -p "$rdb"
    ag2txt "$src"/Devices_Manual_guide/node007[9A-E].html \
        >"$rdb/RKM_Devices_11_RDB.txt"
    cp "$ndk/devices/hardblocks.h" "$ndk/dos/filehandler.h" "$rdb/"
    cp "$AMIGA_DEVCD/NDK/NDK_1.3/Read-Me1.3/HardBlocks" "$rdb/HardBlocks.txt"
    echo "== Amiga RDB: $rdb"
fi
