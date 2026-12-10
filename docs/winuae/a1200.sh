#!/bin/sh

rom=$1
disk=$2

serial_port_socket=TCP://0.0.0.0:1234/wait
gdb_port_socket=2345

winuae \
  -s use_gui=no \
  -s kickstart_rom_file=$1 \
  -s floppy0=$2 \
  -s floppy0type=0 \
  -s nr_floppies=1 \
  -s chipset=aga \
  -s chipset_compatible=A1200 \
  -s chipmem_size=4 \
  -s mbresmem_size=16 \
  -s cachesize=0 \
  -s boot_rom_uae=disabled \
  -s uaeboard=disabled \
  -s rtc=MSM6242B \
  -s ide=a600/a1200 \
  -s eclocksync=Gayle \
  -s cpu_model=68030 \
  -s cpu_speed=real \
  -s cpu_compatible=true \
  -s fpu_model=68881 \
  -s mmu_model=68030 \
  -s serial_port=$serial_port_socket \
  -s debugging_features=gdbserver \
  -s gdb_port=$gdb_port_socket
