#!/bin/sh
# Download the hardware manuals indexed in README.md into pdf/ (not in git:
# they may not be redistributed, D57) and make a searchable text copy of
# each with pdftotext.
#
# Usage: docs/hardware/fetch.sh
#
# Needs wget (NXP refuses curl) and, for the text copies, pdftotext
# (Debian: poppler-utils).
set -e

dir=$(cd "$(dirname "$0")" && pwd)/pdf
mkdir -p "$dir"

# name  sha256 (as verified, D57)  url
manuals="
MC68030UM 07a676828a5e476b96f24a8b963fd06b79b5860dac35166a182205ecbb9c7f95 https://www.nxp.com/docs/en/reference-manual/MC68030UM.pdf
MC68000UM 89b690b1923f8a3cff508567090bcab0bcd07511c2deff8ffa393a08efda18e1 https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf
M68000PRM 06e4864b78da0e815054cead9326b7ec9914661f240fd39a455f2061ff47c4e8 https://www.nxp.com/docs/en/reference-manual/M68000PRM.pdf
MC68881UM bb8cbc5262212a431ecb56fd4e5ba6334ecdc5f5ff996bedd729180c91700f2c https://www.nxp.com/docs/en/reference-manual/MC68881UM.pdf
"

echo "$manuals" | while read -r name sum url; do
    [ -n "$name" ] || continue
    pdf=$dir/$name.pdf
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
