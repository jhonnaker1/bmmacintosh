#
# basilisk.mk - the Basilisk II sources the Mac II kernel builds.
#
# They come from the third_party/macemu submodule (kanjitalk755's macemu,
# BasiliskII/src), which stays as it is: the emulator's portable part with
# its CPU core (uae_cpu: the UAE 68040 with direct addressing, no JIT) and
# the "ieee" FPU, both fixed in copies made while building (B2_CPU_PATCH,
# see src/patches/README.md), the dummy serial, SCSI and
# clipboard drivers, and slirp for the network (B2_SLIRP_SRCS, with
# src/port/ii/slirp/config.h). Not the Unix, SDL or other front ends or
# the JIT; src/port/ii/ is BMMacintosh's front end (B2_PORT_SRCS), with its
# own ExtFS for the SD card (from the Unix one) and Ethernet driver.
#
# The CPU core's tables and opcode handlers are written by two programs
# built for the computer doing the build, build68k and gencpu, as Basilisk
# II's build does (B2_GEN_SRCS; see the Makefile). cpuemu.cpp is compiled
# in eight parts (PART_1 to PART_8), as there.
#
# SRCROOT is where the sources are from where make runs ("" for the Pi
# kernels, "../../" for tools/hostsim).
#
# When updating macemu, check BasiliskII/src/Unix/Makefile.in and
# configure.ac for added or removed files (see docs/UPDATING.md).
#

B2 := $(SRCROOT)third_party/macemu/BasiliskII/src

B2_CORE_SRCS = \
	main.cpp \
	prefs.cpp \
	prefs_items.cpp \
	sony.cpp \
	disk.cpp \
	cdrom.cpp \
	scsi.cpp \
	video.cpp \
	audio.cpp \
	ether.cpp \
	serial.cpp \
	extfs.cpp \
	adb.cpp \
	timer.cpp \
	rom_patches.cpp \
	rsrc_patches.cpp \
	emul_op.cpp \
	macos_util.cpp \
	xpram.cpp \
	user_strings.cpp \
	slot_rom.cpp \
	dummy/clip_dummy.cpp \
	dummy/serial_dummy.cpp \
	dummy/scsi_dummy.cpp \
	dummy/prefs_editor_dummy.cpp \
	uae_cpu/basilisk_glue.cpp \
	uae_cpu/newcpu.cpp \
	uae_cpu/readcpu.cpp \
	uae_cpu/memory.cpp

# The two files of the CPU core that src/patches/basilisk_cpu_patch.diff
# changes: gencpu, which writes the opcode handlers, and the FPU. The
# makefiles copy them and apply it.
B2_CPU_PATCH := $(SRCROOT)src/patches/basilisk_cpu_patch.diff
B2_PATCHED_SRCS = uae_cpu/gencpu.c uae_cpu/fpu/fpu_ieee.cpp

# Written by build68k (cpudefs.cpp) and gencpu (cpustbl.cpp, cpuemu.cpp).
B2_GEN_SRCS = cpudefs.cpp cpustbl.cpp
B2_CPUEMU_PARTS = 1 2 3 4 5 6 7 8

B2_PORT_SRCS = \
	main_ii.cpp \
	video_ii.cpp \
	audio_ii.cpp \
	sys_ii.cpp \
	timer_ii.cpp \
	prefs_ii.cpp \
	menu_ii.cpp \
	extfs_ii.cpp \
	ether_ii.cpp

# slirp, as Basilisk II's Unix build has it (configure.ac). Not all
# warning free either, and it needs -fno-strict-aliasing (as there).
B2_SLIRP_SRCS = \
	bootp.c cksum.c debug.c if.c ip_icmp.c ip_input.c ip_output.c \
	mbuf.c misc.c sbuf.c slirp.c socket.c tcp_input.c tcp_output.c \
	tcp_subr.c tcp_timer.c tftp.c udp.c
B2_SLIRP_CFLAGS = -w -fno-strict-aliasing -I $(SRCROOT)src/port/ii/slirp -I $(B2)/slirp
# BMMacintosh's own, compiled as slirp is: starting it before the Pi's
# network is up.
B2_SLIRP_PORT_SRCS = slirp_start.c

# The FPU: "ieee", with the 68k's 80-bit registers kept as doubles. Upstream
# uses its "mpfr" one on ARM, which has all 80 bits but needs the GMP and
# MPFR libraries. Its sources aren't all warning free: -w.
B2_DEFINES = -DFPU_IEEE
B2_INCLUDES = -I $(SRCROOT)src/port/ii -I $(B2)/uae_cpu -I $(B2)/include
B2_CXXFLAGS = -std=gnu++14 -w $(B2_DEFINES)
