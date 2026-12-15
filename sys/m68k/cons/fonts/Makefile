# The ite fonts (D86, E1): C files generated from the BDF files here.
# The C files are committed; run "make" here after changing a BDF file or
# bdf2font.awk.  The smoke test "fontgen" checks they are up to date.

AWK     ?= awk
FONTS   = spleen8x16.c font8x8.c

all: $(FONTS)

spleen8x16.c: spleen-8x16.bdf decgraphics8x16.bdf bdf2font.awk
	$(AWK) -v name=spleen8x16 -f bdf2font.awk spleen-8x16.bdf decgraphics8x16.bdf >$@.tmp
	mv $@.tmp $@

font8x8.c: font8x8.bdf decgraphics8x8.bdf bdf2font.awk
	$(AWK) -v name=font8x8 -f bdf2font.awk font8x8.bdf decgraphics8x8.bdf >$@.tmp
	mv $@.tmp $@
