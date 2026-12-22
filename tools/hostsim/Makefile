#
# Builds the PC test harness for the emulator ports (see host_sim.c): one
# simulator for each of BMMacintosh's kernels, build/macii_sim (Basilisk
# II) and build/macplus_sim (umac), with the same front end.
#
#   make -C tools/hostsim
#   tools/hostsim/run_tests.sh
#

ROOT := ../..
SRCROOT := ../../
ZLIB := $(ROOT)/third_party/zlib
include $(ROOT)/src/port/ii/basilisk.mk
include $(ROOT)/src/port/plus/umac.mk
include $(ROOT)/src/port/ppc/sheepshaver.mk

ZLIB_SRCS = adler32.c compress.c crc32.c deflate.c inffast.c inflate.c inftrees.c trees.c zutil.c
ZLIB_CFLAGS = -DHAVE_UNISTD_H -DHAVE_STDARG_H -w

CC ?= cc
CXX ?= c++
HOSTCC ?= cc
HOSTCXX ?= c++
OUT := build
GEN := $(OUT)/gen

CFLAGS = -O2 -g
WARN = -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers

# The front end both share.
COMMON_SRCS = frontend.c keymap.c menu.c machine.c osd.c roms.c screen_capture.c
COMMON_OBJS := $(addprefix $(OUT)/port/,$(COMMON_SRCS:.c=.o)) \
               $(addprefix $(OUT)/zlib/,$(ZLIB_SRCS:.c=.o)) \
               $(OUT)/host_sim.o $(OUT)/live.o

# ---- Basilisk II ----------------------------------------------------------------

B2_OBJS := $(addprefix $(OUT)/b2/,$(B2_CORE_SRCS:.cpp=.o)) \
           $(addprefix $(GEN)/,$(B2_GEN_SRCS:.cpp=.o)) \
           $(GEN)/fpu_ieee.o \
           $(foreach n,$(B2_CPUEMU_PARTS),$(GEN)/cpuemu$(n).o) \
           $(addprefix $(OUT)/port/ii/,$(B2_PORT_SRCS:.cpp=.o)) \
           $(addprefix $(OUT)/slirp/,$(B2_SLIRP_SRCS:.c=.o)) \
           $(addprefix $(OUT)/slirp/,$(B2_SLIRP_PORT_SRCS:.c=.o))
B2_FLAGS = $(CFLAGS) $(B2_CXXFLAGS) $(B2_INCLUDES) -I $(GEN)

# ---- SheepShaver --------------------------------------------------------------
# Its objects can go elsewhere (PPC_OUT), as they are big.

PPC_OUT ?= $(OUT)/ppc
SS_OBJS := $(addprefix $(PPC_OUT)/ss/,$(SS_CORE_SRCS:.cpp=.o)) \
           $(addprefix $(PPC_OUT)/ss/,$(SS_CPU_SRCS:.cpp=.o)) \
           $(addprefix $(PPC_OUT)/ss/,$(SS_CPU_C_SRCS:.c=.o)) \
           $(addprefix $(PPC_OUT)/port/,$(SS_PORT_SRCS:.cpp=.o)) \
           $(addprefix $(PPC_OUT)/ii/,$(SS_II_SRCS:.cpp=.o)) \
           $(addprefix $(OUT)/slirp/,$(B2_SLIRP_SRCS:.c=.o)) \
           $(addprefix $(OUT)/slirp/,$(B2_SLIRP_PORT_SRCS:.c=.o))
SS_FLAGS = $(CFLAGS) $(SS_CXXFLAGS) $(SS_INCLUDES) -I $(PPC_OUT)/gen

# ---- umac -----------------------------------------------------------------------

UMAC_OBJS := $(addprefix $(OUT)/umac/,$(UMAC_CORE_SRCS:.c=.o)) \
             $(addprefix $(OUT)/musashi/,$(MUSASHI_SRCS:.c=.o)) \
             $(addprefix $(GEN)/,$(UMAC_GEN_SRCS:.c=.o)) \
             $(addprefix $(OUT)/port/plus/,$(UMAC_PORT_SRCS:.c=.o))
UMAC_FLAGS = $(CFLAGS) $(UMAC_CFLAGS) $(UMAC_INCLUDES) -I $(GEN)

all: $(OUT)/macii_sim $(OUT)/macplus_sim $(OUT)/macppc_sim $(OUT)/cpu_test

ppc: $(OUT)/macppc_sim

$(OUT)/macii_sim: $(COMMON_OBJS) $(B2_OBJS)
	$(CXX) -o $@ $^ -lm

# The CPU core by itself.
$(OUT)/cpu_test: $(OUT)/cpu_test.o $(GEN)/fpu_ieee.o \
                 $(addprefix $(GEN)/,$(B2_GEN_SRCS:.cpp=.o)) \
                 $(foreach n,$(B2_CPUEMU_PARTS),$(GEN)/cpuemu$(n).o) \
                 $(addprefix $(OUT)/b2/uae_cpu/,basilisk_glue.o newcpu.o readcpu.o memory.o)
	$(CXX) -o $@ $^ -lm

$(OUT)/cpu_test.o: cpu_test.cpp $(GEN)/cputbl.h $(ROOT)/src/port/ii/sysdeps.h
	@mkdir -p $(dir $@)
	$(CXX) $(B2_FLAGS) -c -o $@ $<

$(OUT)/macplus_sim: $(COMMON_OBJS) $(UMAC_OBJS)
	$(CC) -o $@ $^ -lm

$(OUT)/macppc_sim: $(COMMON_OBJS) $(SS_OBJS)
	$(CXX) -o $@ $^ -lm

# The interpreter's instruction handlers, instantiated from ppc-decode.cpp's
# table by genexec.pl (as SheepShaver's build does).
$(PPC_OUT)/gen/ppc-execute-impl.cpp: $(SS)/kpx_cpu/src/cpu/ppc/ppc-decode.cpp $(SS)/kpx_cpu/src/cpu/ppc/genexec.pl
	@mkdir -p $(dir $@)
	$(CXX) -E $(SS_CXXFLAGS) $(SS_INCLUDES) -DGENEXEC $< | perl $(SS)/kpx_cpu/src/cpu/ppc/genexec.pl > $@

$(PPC_OUT)/ss/kpx_cpu/src/cpu/ppc/ppc-execute.o: $(PPC_OUT)/gen/ppc-execute-impl.cpp $(ROOT)/src/port/ppc/limit_log.h
$(PPC_OUT)/ss/kpx_cpu/src/cpu/ppc/ppc-execute.o: SS_FLAGS += -include $(ROOT)/src/port/ppc/limit_log.h

$(PPC_OUT)/ss/%.o: $(SS)/%.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(SS_FLAGS) -c -o $@ $<

$(PPC_OUT)/ss/%.o: $(SS)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -w $(SS_DEFINES) $(SS_INCLUDES) -c -o $@ $<

$(PPC_OUT)/port/%.o: $(ROOT)/src/port/ppc/%.cpp $(ROOT)/src/port/ppc/ppc.h $(ROOT)/src/port/bmmac.h
	@mkdir -p $(dir $@)
	$(CXX) $(SS_FLAGS) -c -o $@ $<

$(PPC_OUT)/ii/%.o: $(ROOT)/src/port/ii/%.cpp $(ROOT)/src/port/ii/ii.h $(ROOT)/src/port/bmmac.h
	@mkdir -p $(dir $@)
	$(CXX) $(SS_FLAGS) -c -o $@ $<

# Basilisk II's CPU tables and opcode handlers, as its build makes them
# (Unix/Makefile.in): build68k and gencpu are built for this computer.
# (basilisk.mk: a build folder from before a change of core starts again.)
$(GEN)/build68k: $(B2)/uae_cpu/build68k.c $(ROOT)/src/port/ii/basilisk.mk
	@mkdir -p $(GEN)
	$(HOSTCC) $(B2_INCLUDES) -o $@ $<

$(GEN)/cpudefs.cpp: $(GEN)/build68k $(B2)/uae_cpu/table68k
	$(GEN)/build68k < $(B2)/uae_cpu/table68k > $@

# The CPU core's files that BMMacintosh fixes, copied and patched.
B2_PATCHED := $(GEN)/patched
$(B2_PATCHED)/done: $(addprefix $(B2)/,$(B2_PATCHED_SRCS)) $(B2_CPU_PATCH)
	mkdir -p $(B2_PATCHED)/BasiliskII/src/uae_cpu/fpu
	for f in $(B2_PATCHED_SRCS); do \
	    cp "$(B2)/$$f" "$(B2_PATCHED)/BasiliskII/src/$$f" || exit 1; done
	patch -s -p1 -d $(B2_PATCHED) < $(B2_CPU_PATCH)
	touch $@

$(GEN)/gencpu: $(GEN)/cpudefs.cpp $(B2_PATCHED)/done $(B2)/uae_cpu/readcpu.cpp
	$(HOSTCXX) $(B2_DEFINES) $(B2_INCLUDES) -I $(GEN) -w -c -o $(GEN)/gencpu.o \
	    -x c $(B2_PATCHED)/BasiliskII/src/uae_cpu/gencpu.c
	$(HOSTCXX) $(B2_DEFINES) $(B2_INCLUDES) -I $(GEN) -w -o $@ \
	    $(GEN)/gencpu.o $(B2)/uae_cpu/readcpu.cpp $(GEN)/cpudefs.cpp

$(GEN)/fpu_ieee.o: $(B2_PATCHED)/done $(GEN)/cputbl.h $(ROOT)/src/port/ii/sysdeps.h
	$(CXX) $(B2_FLAGS) -c -o $@ $(B2_PATCHED)/BasiliskII/src/uae_cpu/fpu/fpu_ieee.cpp

# gencpu writes into the current folder.
$(GEN)/cpuemu.cpp: $(GEN)/gencpu
	cd $(GEN) && ./gencpu

$(GEN)/cpustbl.cpp $(GEN)/cputbl.h: $(GEN)/cpuemu.cpp

$(GEN)/cpuemu%.o: $(GEN)/cpuemu.cpp $(ROOT)/src/port/ii/sysdeps.h
	@$(CXX) $(B2_FLAGS) -DPART_$* -c -o $@ $<

$(GEN)/%.o: $(GEN)/%.cpp $(GEN)/cputbl.h $(ROOT)/src/port/ii/sysdeps.h
	@$(CXX) $(B2_FLAGS) -c -o $@ $<

$(OUT)/b2/%.o: $(B2)/%.cpp $(GEN)/cputbl.h $(ROOT)/src/port/ii/sysdeps.h
	@mkdir -p $(dir $@)
	@$(CXX) $(B2_FLAGS) -c -o $@ $<

$(OUT)/port/ii/%.o: $(ROOT)/src/port/ii/%.cpp $(ROOT)/src/port/ii/ii.h \
                    $(ROOT)/src/port/ii/sysdeps.h $(ROOT)/src/port/bmmac.h $(ROOT)/src/port/osd.h $(GEN)/cputbl.h
	@mkdir -p $(dir $@)
	$(CXX) $(B2_FLAGS) -c -o $@ $<

$(OUT)/slirp/%.o: $(B2)/slirp/%.c $(ROOT)/src/port/ii/slirp/config.h
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) $(B2_SLIRP_CFLAGS) -c -o $@ $<

$(OUT)/slirp/%.o: $(ROOT)/src/port/ii/slirp/%.c $(ROOT)/src/port/ii/slirp/config.h
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) $(B2_SLIRP_CFLAGS) -c -o $@ $<

# Musashi's opcode handlers, written by its m68kmake from m68k_in.c.
$(GEN)/m68kmake: $(MUSASHI)/m68kmake.c
	@mkdir -p $(GEN)
	$(HOSTCC) -o $@ $<

$(GEN)/m68kops.h: $(GEN)/m68kops.c

# m68kmake writes m68kops.h with it.
$(GEN)/m68kops.c: $(GEN)/m68kmake $(MUSASHI)/m68k_in.c
	$(GEN)/m68kmake $(GEN) $(MUSASHI)/m68k_in.c

$(GEN)/m68kops.o: $(GEN)/m68kops.c
	@$(CC) $(UMAC_FLAGS) -c -o $@ $<

$(OUT)/umac/main.o: UMAC_FLAGS += $(UMAC_MAIN_CFLAGS)

$(OUT)/umac/%.o: $(UMAC)/src/%.c $(GEN)/m68kops.h $(ROOT)/src/port/plus/sonydrv.h $(ROOT)/src/port/plus/umac.mk
	@mkdir -p $(dir $@)
	@$(CC) $(UMAC_FLAGS) -c -o $@ $<

$(OUT)/musashi/%.o: $(MUSASHI)/%.c $(GEN)/m68kops.h
	@mkdir -p $(dir $@)
	@$(CC) $(UMAC_FLAGS) -c -o $@ $<

$(OUT)/port/plus/%.o: $(ROOT)/src/port/plus/%.c $(ROOT)/src/port/plus/plus.h $(ROOT)/src/port/bmmac.h $(ROOT)/src/port/osd.h $(GEN)/m68kops.h
	@mkdir -p $(dir $@)
	$(CC) $(UMAC_FLAGS) -std=gnu11 $(WARN) -c -o $@ $<

# The front end.
$(OUT)/port/%.o: $(ROOT)/src/port/%.c $(ROOT)/src/port/bmmac.h \
                 $(ROOT)/src/port/osd.h $(ROOT)/src/host.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -std=gnu11 -I $(ZLIB) $(WARN) -c -o $@ $<

$(OUT)/zlib/%.o: $(ZLIB)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) $(ZLIB_CFLAGS) -c -o $@ $<

$(OUT)/host_sim.o: host_sim.c live.h $(ROOT)/src/host.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Wall -c -o $@ $<

$(OUT)/live.o: live.c live.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Wall -Wextra -DLIVE_HTML=\"$(abspath live.html)\" -c -o $@ $<

clean:
	rm -rf $(OUT)

.PHONY: all ppc clean
