#!/bin/sh
# Download the hardware manuals indexed in README.md into pdf/ (not in git:
# they may not be redistributed, D57) and make a searchable text copy of
# each with pdftotext. With AMIGA_DEVCD set to a mounted Amiga Developer CD
# v2.1, also copy its Amiga Hardware Reference Manual into amiga-hrm/.
#
# Usage: [AMIGA_DEVCD=/mnt] docs/hardware/fetch.sh
#
# Needs wget (NXP refuses curl, bitsavers refuses wget's own user agent)
# and, for the text copies, pdftotext (Debian: poppler-utils). The Atari
# manuals go into pdf/atari/.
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
atari/Atari_TT030_Hardware_Reference_Manual_1990-06_Toolkit_B1-90a c1f646d766b77b45813321172d9bdd765b040fb81f38f4506f44539d56cb3b48 https://archive.org/download/rearc_atari-st-e-tt-toolkit-b1-90a-atari-tt-030-hardware-reference-manual-1990-06/Atari%20ST%28E%29-TT%20Toolkit%20-%20B1-90a%20Atari%20TT030%20Hardware%20Reference%20Manual%20%281990-06%29%28Atari%29%28US%29.pdf
atari/TT030_Companion_1_Developers_Notes_rearc 28e3f31e3bb950b3513192f730d646fbc1de6351243977158e5745472a6d924f https://archive.org/download/rearc_the-tt030-companion-1-developers-notes-for-the-atari-tt030-199x/The%20TT030%20Companion%201%20-%20Developer%27s%20Notes%20for%20the%20Atari%20TT030%20%28199x%29%28Atari%29%28US%29.pdf
atari/The_Atari_TT030_Companion_Developers_Notes_undated_text 45718e8c82d811139a3d4af9953206ba892295414b1c103b7c80d47e003ec725 https://archive.org/download/The_Atari_TT030_Companion_Developers_Notes_undated/The_Atari_TT030_Companion_Developers_Notes_undated_text.pdf
atari/TT030_TOS_Release_Notes_3rd_Edition_Sep_6_1991_text aa55956d441cc6f9f836c51bcb023abfa9d493584ffc3f17090bca646d342951 https://archive.org/download/TT030_TOS_Release_Notes_3rd_Edition_Sep_6_1991/TT030_TOS_Release_Notes_3rd_Edition_Sep_6_1991_text.pdf
atari/Atari_VME_Expansion_for_TT030_and_MegaSTE_Products_Jul_19_1991_text 9fb67f1285978983f12e4c44de04e1ec57fb0e2239f766b067214c6ba004e3cb https://archive.org/download/Atari_VME_Expansion_for_TT030_and_MegaSTE_Products_Jul_19_1991/Atari_VME_Expansion_for_TT030_and_MegaSTE_Products_Jul_19_1991_text.pdf
atari/Atari_ST_Engineering_Hardware_Specification_1986-01-07_Toolkit_B1-50 da6ad6572f99bbc31353efe4cf5fdcfd51d1f01a80f26471b42d70477b4a7e0b https://archive.org/download/rearc_atari-st-e-tt-toolkit-b1-50-engineering-hardware-specifications-of-the-ata/Atari%20ST%28E%29-TT%20Toolkit%20-%20B1-50%20Engineering%20Hardware%20Specifications%20of%20the%20Atari%20ST%20Computer%20System%20%281986-01-07%29%28Atari%29%28US%29.pdf
atari/Atari_Hitchhikers_Guide_to_the_BIOS_1990-03-05_Toolkit_B1-30 695044037008ac671db276085d96d30a180771093dc0904c80b75863b470dd5f https://archive.org/download/rearc_atari-st-e-tt-toolkit-b1-30-a-hitchhikers-guide-to-the-bios-1990-03-05/Atari%20ST%28E%29-TT%20Toolkit%20-%20B1-30%20A%20Hitchhikers%20Guide%20to%20the%20BIOS%20%281990-03-05%29%28Atari%29%28US%29.pdf
atari/Atari_GEMDOS_Reference_Manual_1990-03-07_Toolkit_B1-20 bcaae034058bbf08523493eaef8f5db277dd5ec6690bae877d4069b92649da11 https://archive.org/download/rearc_atari-st-e-tt-toolkit-b1-20-atari-gemdos-reference-manual-1990-03-07/Atari%20ST%28E%29-TT%20Toolkit%20-%20B1-20%20Atari%20GEMDOS%20Reference%20Manual%20%281990-03-07%29%28Atari%29%28US%29.pdf
atari/Atari_Pexec_Cookbook_1991-09-06_Toolkit_B1-21 1499353c21c08f7dbbc5f2e325f74cc8262341a56837d26b798d7aac6205c543 https://archive.org/download/rearc_atari-st-e-tt-toolkit-b1-21-pexec-cookbook-1991-09-06/Atari%20ST%28E%29-TT%20Toolkit%20-%20B1-21%20Pexec%20Cookbook%20%281991-09-06%29%28Atari%29%28US%29.pdf
atari/AHDI_3.00_Release_Notes_Apr_18_1990_text 636b9fc14c52e6ea6bf8d7dbaf2ccf49a427b9dea428ab80d9207f4f98b69d9d https://archive.org/download/AHDI_3.00_Release_Notes_Apr_18_1990/AHDI_3.00_Release_Notes_Apr_18_1990_text.pdf
atari/Atari-Compendium 9684dfab5dd872a385d8a82efe60ea24b759de213bac5582dd273792bcb4b266 https://info-coach.fr/atari/software/_development/Atari-Compendium.pdf
atari/MC68901_Multi-Function_Peripheral_Jan84 5441a092562cc5b55bb167298030647622132e0061c0be8d976e25fb60ba959c https://bitsavers.org/components/motorola/68000/MC68901_Multi-Function_Peripheral_Jan84.pdf
atari/SP-1051_NCR_5380-53C80_SCSI_Interface_Chip_Design_Manual_Mar86 8bf11ad5a6f25358917194b63f9c00d1f7ddaf3a76b3bae28bd9d721e9d19240 https://bitsavers.org/components/ncr_symbios/scsi/5380/SP-1051_NCR_5380-53C80_SCSI_Interface_Chip_Design_Manual_Mar86.pdf
atari/ZiLOG_SCC_ESCC 3cd4feb7e6e6cd2747f35fbe178459d395efeff4fabcaafaacb6b14a78fec177 https://archive.org/download/ZiLOG_SCC_ESCC/ZiLOG_SCC_ESCC.pdf
atari/PS011708-0115_Zilog_Z80C30_Z85C30_Product_Specification feb4b46341bf20cab3ce5e555b02b7c13e1c2422cb12a9ba2dbfa121d0a34faa https://web.archive.org/web/20251030134608id_/https://www.zilog.com/docs/serial/ps0117.pdf
atari/MC146818_datasheet_revision_D 9e756351e883048c9808357c6195ad91db2cd6c0339705621096c584e0854030 https://archive.org/download/MC146818-datasheet-revision-D/MC146818_datasheet_revision_D.pdf
atari/Motorola_MC6850_ACIA_1985_text cdb1261dccb9bf0ff6d56d6d488601b2b0e468cd17a0f4b09f91efbc56f1265e https://archive.org/download/Motorola_MC6850_ACIA_1985/Motorola_MC6850_ACIA_1985_text.pdf
atari/Intelligent_Keyboard_ikbd_Protocol_Feb_26_1985_text fe2591ed08b5a60d4465b6a44fa5f5b2ba2279243f125d43001a6a6a8834abef https://archive.org/download/Intelligent_Keyboard_ikbd_Protocol_Feb_26_1985/Intelligent_Keyboard_ikbd_Protocol_Feb_26_1985_text.pdf
atari/WD1772_text b668084633011e33184c7bc3457b182e67d10a27618f3240473fe50cb0ead0a6 https://archive.org/download/WD1772/WD1772_text.pdf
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
        mkdir -p "$(dirname "$pdf")"
        wget -q -U Mozilla/5.0 -O "$pdf.tmp" "$url"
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
