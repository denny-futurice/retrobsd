# Build RetroBSD for the 68030 and boot it in QEMU (virt).
#
#   docker build -t retrobsd .
#   docker run --rm -it retrobsd
#
# The container builds the tools, kernel, userland and sdcard.img, then
# boots it on the terminal. Log in as root (no password); quit with Ctrl-A x.
FROM debian:stable

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        gcc-m68k-linux-gnu binutils-m68k-linux-gnu qemu-system-misc \
        gcc libc6-dev make byacc bison flex groff-base vim-tiny git \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /retrobsd
COPY . .
# Drop any build output copied from the host tree. .git is copied so that
# newvers.sh can number the kernel build from the commit count.
RUN make cleanall >/dev/null

CMD ["./boot-retrobsd.sh"]
