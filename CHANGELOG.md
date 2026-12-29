# Changelog

## Unreleased

- With `enable_logging=file`, a crash or a freeze after start up leaves its
  report in `bmmac.log`: it was only saved if the Pi crashed before the
  emulator started. The log is also written to the card at once for the
  first 30 seconds, and says when it sets the display's rate and starts the
  Mac

## 0.4.2 – 2026-12-29

Tested on a Pi 4 B at 720p and 1080p, the Mac II and the Mac Plus.

- Pi 4 and 5 at 720p (the Pi 4's default): the Mac II and the Power Mac use
  BMMacintosh's display driver again, at the Mac's exact 60.15 Hz. Since
  0.1.2 they fell back to the firmware's framebuffer when they started, as
  their first, empty picture was too large to shrink to 720 lines
- Pi 4 and 5: a Mac screen larger than the display (1024x768 and up at
  720p, 1600x1200 at 1080p) is shrunk smoothly, not by leaving out lines and
  columns, which made its text unreadable

## 0.4.1 – 2026-12-24

Tested on a Pi 5 with all three Macs.

- Basilisk II and SheepShaver updated to kanjitalk755's macemu of
  2026-12-24 (`f86d477a`), which has BMMacintosh's fixes to the Mac II's 68k
  core, so they are no longer patched in while building. New in it: FSCALE
  by very large numbers
- The log says every 10 seconds how long the Mac waited for its disks and
  the shared folder (after BMNeXT and BMAmiga)

## 0.4.0 – 2026-12-22

From BMAtariST, BMNeXT, BMDOS and BMAmiga, and newer Basilisk II and
SheepShaver. Tested on a Pi 5 with all three Macs.

- Basilisk II and SheepShaver updated to kanjitalk755's macemu of
  2026-12-20 (`98321066`). The Mac II has another 68k core: upstream
  dropped the one it had on ARM for the one it uses everywhere else. In the
  PC simulator it is 10 to 25% faster, and System 7.0 to Mac OS 8.1 start
  to the same pictures as before
- The Mac II's floating point is upstream's "ieee" emulation. It has the
  68040's single and double precision instructions (FSADD, FDMUL and so on:
  most were illegal instructions before), rounds FINT and FINTRZ of any size and
  sets the inexact flag, which the Quadra's ROM needs for x^y
- Fixed in that core, in copies made while building
  (`src/patches/basilisk_cpu_patch.diff`): CAS2 stored both values at the
  first address, CAS.B and CAS.W overwrote the whole register, MOVES
  mistook its next instruction, bit fields in a register didn't wrap, and
  FSCALE gave wrong numbers. `tools/hostsim/cpu_test.cpp` checks them
- The Mac Plus's pointer no longer trails the mouse: umac gave the Mac one
  step of it every 5 ms (three pixels a frame), so the pointer moved on
  after the mouse had stopped, lost part of fast movements, and was too slow
  for the Mouse control panel's speeds to matter. The Mac now has all of a
  frame's movement before it draws the pointer
- Files over 2 GB in the shared folder no longer show the Mac a negative
  size (macemu)
- Screen captures: Shift+F12, or **Take Screen Capture** in the web UI,
  saves the Mac's screen as a numbered PNG in the card's `screencaptures`
  folder, at its own size and in its own colours. The web UI's new **Screen
  Captures** page lists them or shows them as a gallery, to view, download
  and delete (from BMAtariST and BMA800XL 2.0)
- Pi 4 and 5: a frame that is a little late for the display is shown at the
  next refresh without waiting for another one, so frames that take
  slightly too long no longer halve the frame rate. There are three picture
  buffers instead of two (two on the Pi 5 where three don't fit in the
  firmware's framebuffer) and three display lists (from BMAtariST, after
  BMDOS)
- Changing a Wi-Fi setting in the menu keeps a Wi-Fi key of 64 hex digits
  (it was cut to 63 and put in quotes, which broke Wi-Fi) and a password
  with a " in it
- Requests to the firmware from two cores can't mix up their answers, such
  as the Pi 5's fan reading a wrong temperature (in Circle since)
- Files in the Mac II's and Power Mac's shared folder have their dates: the
  Mac saw 1970 for all of them, and setting a date did nothing. FAT keeps
  the modification date; creation dates still aren't shown
- Faster seeking in big disk images (FatFs's fast seek): a seek back
  followed the file's cluster chain from its start, reading the card each
  time. The Mac Plus's disk has it from circle-newlib, the Mac II's and
  Power Mac's from `src/sdcard/sd_fs_fatfs.c`
- USB sticks can be exFAT, as those over 32 GB are sold. The SD card is
  still FAT32. A disk image over 4 GB, which exFAT allows, is refused, and
  the web UI shows and downloads such files whole
- USB receivers whose mouse was found but didn't move, for having a
  vendor-specific part before it (the Geezer 2.4G set): Circle's mouse
  driver took that for the mouse. Unconfirmed: nobody has tried it on such
  a receiver yet
- `tools/sdfs`: PC tests of the SD card's file access on Circle's own
  FatFs, on FAT32 and exFAT

## 0.3.1 – 2026-11-20

- The CRT effect on a display taller than 1080 lines (issue #2): the Pi 4
  and 5 drew it at a whole fraction of the size shown, which the display
  enlarged, and an 800x600 Mac on a 1920x1200 display was drawn at
  exactly 600 lines, one to each of the Mac's, where the scanlines vanish.
  With less than 1.2 lines drawn to a line of the Mac's, it is now drawn
  at the most lines the ARM draws (1080; 720 curved and smooth) and the
  display enlarges it smoothly (`CrtDrawSize()`, `src/av/layout.h`, with
  tests in `tools/pi4scaler`). Tested on a Pi 4 at 1080p with the same
  case at 640x480 (curved, smooth, `scale=0.889`): drawn at 960x720, 60
  frames a second

## 0.3.0 – 2026-11-19

From BMA800XL 1.4.3 to 1.4.6:

- The Pi 5 runs at its full clock speed, 2.4 GHz, not the 1.5 GHz the
  firmware leaves it at (the Pi Zero to 4 already ran at theirs): the
  Power Mac's PowerPC ran up to 31 million blocks a second in Mac OS 9 on
  a Pi 5, from 24 (from BMAmiga, which had it from BMNeXT; BMA800XL's
  `fast=true` does the same). The log gives the clock
- The Pi 5's fan (the Active Cooler or a case fan) is driven from the
  chip's temperature, with Raspberry Pi OS's steps; the power button's
  code moved to `src/pi45/board.cpp` with it
- The Pi 5's HDMI sound clock is set also when the display's mode is kept
  (the display had no 60.15 Hz mode): the sound could be off pitch
- USB sticks: up to three, FAT32 or FAT16, as `USB:`, `USB2:` and `USB3:`.
  The menu's file browser has a **[ Drives ]** page for them, and the web
  UI shows them. Disk images can be used from them
- Web UI: uploads about five times faster, no more "upload truncated"
  (Circle's TCP receive window, `src/patches/`), idle connections kept
  open until a request arrives, and the file list sorted by name, size or
  date
- CI: the PC tests run alongside the boards, each board on its own
  runner (the display, scaler and memory tests too)

Also:

- Basilisk II and SheepShaver updated to kanjitalk755's macemu of
  2026-11-19 (`0407cbd5`): ExtFS fixes for Mac OS 9 (Navigation Services'
  Open and Save dialogs and the File Manager on the *SD Card* shared
  folder crashed or failed), and SheepShaver's PowerPC gains the `stfiwx`
  instruction (an illegal instruction before)
- The web UI on the Power Mac: its settings file is `macppc.prefs` (it
  named `bmmac.cfg`), which can be edited in the browser as `macii.prefs`
  can
- The card's README.txt, the user guide and other documents describe the
  three Macs (some still had two), with the Power Mac's files on the card,
  the `ppc_max_blocks` and `gpio_joysticks` options, and the simulator's
  USB sticks and sound blocks; comments from the family's other emulators
  corrected
- A ROM whose name is too long to keep (over 199 characters with its
  folder) is left out, with a line in the log, rather than listed and then
  not found

## 0.2.0 – 2026-11-12

- The Power Mac: a third Mac, SheepShaver's PowerPC Macintosh, for the
  Pi 5 (`macppc_2712.img`; Machine in the menu). Mac OS 8.6 to 9.0.4 with
  a "Mac OS ROM" file (1.1 to 1.6), or 7.5.5 to 9.0.4 with an Old World PCI
  Power Mac's 4 MB ROM (the 7200 to 9600's, 6400's, 6500's and beige G3's;
  tested in the PC simulator, and Mac OS 9.0.4 with ROM 1.6 on a Pi 5,
  Internet Explorer on the network included); 16 MB to
  1 GB; screens up to 1600x1200; the Mac II's disks, shared folder, sound
  and network. Its PowerPC is interpreted (SheepShaver has no JIT for
  ARM): usable on a Pi 5, not fast. Settings in `macppc.prefs`, its NVRAM
  in `macppc.nvram`. A Pi 4 kernel is built too (`macppc8-rpi4.img`), for
  tests in QEMU only (not run yet): the Machine menu offers the Power Mac
  on a Pi 5 only
- Faster on the Pi 4 and 5: only the lines of the Mac's screen that
  changed are drawn again, and core 3 shows the frames, so the emulator's
  core no longer waits for the display (the Mac II and the Mac Plus too;
  the Power Mac runs until a frame is due). Tested on a Pi 5: the Power
  Mac's PowerPC went from 40-60% of the time to 81-95%
- PowerPC ROMs are found in the roms folder: Mac OS ROM files (they start
  with "<CHRP-BOOT>") and Old World 4 MB ROMs (by their board's name).
  The ones SheepShaver can't start are left out of the menu (Mac OS ROM
  1.2.1, 1.8.1, 2.5.1 and later; the G3's "v3" ROM), the tested ones are
  named (Mac OS ROM 1.6, Power Mac 6500...), and the newest good Mac OS
  ROM file is the default
- The Power Mac's memory outside RAM and the ROM reads as zeros, as in
  SheepShaver's Unix port, and the ROM can't be written once Mac OS
  starts (before, a write to missing memory read back, so Mac OS could
  take it for RAM)
- The Mac II's Model in the menu: the Quadra 900 (a 68040, as before) or
  the Mac IIci (a 68030), which System 7.0 to 7.1.3 need (7.0 and 7.0.1
  say the disk won't work on this Mac, 7.1.3 crashes). Tested: System
  7.0, 7.0.1, 7.1.3, 7.5.5, 7.6.1 and Mac OS 8.1 with the Quadra 800's
  and the IIci's ROMs. The log names the CPU set
- Better sound:
  - The Mac II and the Power Mac make their sound 2048 frames at a time
    (43 ms), not 512: Mac OS was often slower to answer than 512 frames
    lasted, the output ran dry, and the sound was stretched to fill the
    gaps (lower and warbling: the Power Mac stretched 251 of 266 blocks of
    an alert sound). Their sound buffer is three blocks (129 ms).
  - A sound request Mac OS hasn't answered in half a second is made again
    (Mac OS waits for an alert sound to end: the Power Mac froze playing
    alert sounds).
  - The Mac Plus's 22 kHz sound goes to the output's 48 kHz between its
    samples, with a 7 kHz low pass as the Mac's own filter, not each
    sample repeated (harsh overtones).
  - The playback rate is steered by the sound buffer's level over about
    half a second, by 0.5% at most: the Pi 5's HDMI takes 32 ms at a
    time, and steering by the level as it swung made the pitch waver by
    nearly 1% 31 times a second (a metallic sound). An empty buffer (at
    the start, or after the Mac stalled) is filled to half with silence,
    rather than the sound stretched to fill it
  - The sound buffer holds three of the output's blocks at least: the Pi
    5's HDMI takes 32 ms (1536 frames) at a time and pads a short block
    with silence (97 ms at least on the Pi 5).
  - `sound_test=1` in `cmdline.txt`: the first 8 seconds of each Mac's
    sound are a 440 Hz tone, through the same path (a clean tone means the
    output is fine). The log gives the sound's figures every 10 s: frames
    a second, dropped, stretched, the queue's lowest and highest.
  - The PC simulator's `BMMAC_SIM_CHUNK` takes the sound in blocks too,
    and a test checks none is short
- SheepShaver's message for each illegal instruction is logged the first
  16 times only (a crashed Mac otherwise fills the log)

## 0.1.5 – 2026-11-10

- Restarting the Mac no longer uses up the Pi's memory. Circle's heap never
  reuses a freed block bigger than 512K, and each start of a Mac freed and
  allocated big ones again: the Mac II's memory (up to 520 MB with a
  512 MB Mac), its screen's 7.7 MB copy and Basilisk II's 2.6 MB
  instruction table, and the Mac Plus's RAM; the Pi 4 and 5 also made
  their picture and CRT tables again (8 MB each at 1080p) whenever the
  Mac's screen or the menu's Screen Size changed. So after some restarts
  the Mac could no longer start, the sooner the more memory it had. Big
  blocks are now kept when freed and given again
  (`src/port/bigalloc.c`, from BMAtariST and BMNeXT; malloc, calloc,
  realloc, free and C++'s new and delete are wrapped). Tested on a Pi 5:
  a 512 MB Mac II restarted six times. `tools/bigalloc` tests it on the
  PC, with a thousand restarts

## 0.1.4 – 2026-11-03

- The Mac II reaches the Internet from a Pi (issue #5): it had an address
  but no name could be looked up and no connection made. On the Pi slirp's
  sockets (Circle's) were asked not to wait with newlib's MSG_DONTWAIT
  (1 << 20), not Circle's (0x40), and Circle refused every datagram sent.
  Tested on a Pi 5: DNS, and Internet Explorer 4 loading web pages. UDP
  sockets are bound when made, an error reading one no longer turns into
  an ICMP "unreachable" for the Mac, and the log names slirp's DNS server
  and the first datagrams and connections, with Circle's result
- `netprobe=1` in `cmdline.txt`: once the Pi's network is up, the Mac II's
  network is asked for an address and a name as the Mac would, and the
  answers logged, a test of the network without a program on the Mac.
  The PC simulator's `netprobe dhcp|dns` does the same
- The Mac II's network (slirp) starts with the Mac, not once the Pi's own
  network is up: the Mac asks for its address as Mac OS starts, and the
  Pi's Wi-Fi can take longer than it waits (19 s on a Pi 5). Its DNS
  server comes when the Pi's network does. slirp also sets its own
  10.0.2.x addresses when there is no DNS server yet, which it skipped

## 0.1.3 – 2026-10-30

- The Mac II's menu puts floppy images into an empty floppy drive again,
  instead of saying both drives are full (issue #4): an empty floppy
  drive's name is "", as the empty CD-ROM drive's is, and the floppy
  drives were taken for CD-ROM drives

## 0.1.2 – 2026-10-30

- A picture wider than the display (a 4:3 or 3:2 Mac on a 5:4 monitor)
  keeps its shape: as wide as the display, with bars above and below,
  where its width was cut and it came out squashed (issue #3). In sharp
  mode it is drawn at fewer whole multiples of its lines to fit. On the
  Pi 3, 2 and Zero a smaller Screen Size now narrows the picture as well
  as shortening it. All three display paths use one layout
  (`src/av/layout.h`), tested on the PC for every Mac screen on 16:9,
  16:10 and 5:4 displays (`tools/pi4scaler`)
- `tools/qemu/run_qemu.sh` starts a Pi 4 kernel in QEMU and prints its
  log, for crashes before the log reaches the SD card (from BMAmiga)
- The Mac II's screen can also be 1600x1200 (Apple's 20-inch ColorSync
  Display's largest size), offered when the display has 800 lines or more
  (1080p, 1920x1200): a screen taller than the display is shrunk to it,
  and the Pi's display hardware shrinks to two thirds at most

## 0.1.1 – 2026-10-28

- The web UI saves `config.txt` and the other settings files, and shuts
  down and restarts the Pi, again: the Pi checked for a different header
  name from the one its pages send (issue #2). Uploading over a file the
  Pi protects (`config.txt`, `cmdline.txt`) now says to edit it instead
- The Mac II's screen can also be 832x624, 1152x870 and 1280x1024
  (Apple's monitors' sizes); on the Pi 4, a screen taller than the display
  is shrunk to it in sharp mode rather than drawn past its end
- The Mac II's speed in the menu says it keeps up (the share of the Mac's
  frames shown) and that its CPU runs at full speed, which is often
  several times a real Quadra's; it isn't timed to one
- The User Guide says why there is no startup chime, and that screens
  bigger than 1280x1024 are left out for now

## 0.1.0 – 2026-10-28

The first BMMacintosh: BMAtariST 0.1.0 (itself from BMApple2, BMCoco,
BMA800XL and BMC64), with Hatari replaced by two 68k Macs, each a kernel
of its own.

- The Mac II and Quadra (`macii*.img`, the Pi 4 and 5): Basilisk II from
  kanjitalk755's macemu, with its ARM CPU core (uae_cpu_2021: a 68040 with
  an FPU), direct addressing, 8 to 256 MB, screens of 640x480 to 1024x768
  in black and white to millions of colours, sound, and its tick, sound and
  disks driven from the frame loop (no threads, VOSF or JIT).
  Where the Mac reads or writes memory it doesn't have, it reads 0 and its
  writes are dropped, as Basilisk II on Unix skips them
- The Mac II's network: Basilisk II's slirp, in the background, through
  the Pi's Ethernet or Wi-Fi (DHCP gives the Mac 10.0.2.15; its TCP and
  UDP go out from the Pi's address), on Circle's own sockets on the Pi,
  which connect without holding up the Mac
- Hard disk images (raw or with an Apple partition map, up to 4 GB: read
  and written through FatFs itself, past newlib's 2 GB seek), two floppy drives
  and a CD-ROM drive that take images while the Mac runs, and the card's
  `shared` folder as a disk on the Mac's desktop (ExtFS, on FAT)
- The Mac Plus (`macplus*.img`, every Pi): umac by Matt Evans with Musashi,
  the Mac Plus's ROM with 128K to 4 MB, its disk read and written in place
  through a disk driver of BMMacintosh's own (Basilisk II's, GPL version 2
  or later, in place of umac's, marked "GPLv2"), its sound buffer played;
  its keyboard with the arrow keys and keypad (the Instant command umac
  doesn't answer, answered in front of it), and a locking Caps Lock; its
  clock chip, with the Pi's time and its parameter RAM kept on the card
  (`macplus.pram`); DiskCopy 4.2 images (their checksum kept right), and
  hard disks with an Apple partition map (their first HFS partition); its
  sound at the volume and from the buffer the Mac chooses, and off when
  the Mac switches it off
- Switching Macs from the menu (Machine), which rewrites `config.txt`'s
  `kernel=` lines and restarts the Pi, as BMC64 switched machines
- The user's own ROMs, as files or as MAME's zipped sets (whose chips are
  put back together); `tools/mac_media.py` makes ROM files and raw disk
  images from MAME's
- Keys pressed while the Mac starts reach it (Shift for no extensions)
- A Mac-style menu (F12) with the Linux console's font; the keyboard as a
  Mac's (Alt Command, the Windows key Option); gamepads as the mouse
- The PC simulator's tests boot both Macs' ROMs, and with the user's disks
  Mac OS 8.1 and System 4.3 to the Finder
- Left out for now (see the User Guide's *Left out, for now*): Basilisk
  II's JIT (x86 only), saved states, and a second drive on the Mac Plus

Tested in the PC simulator; all seven kernels build. On a Raspberry Pi 5
the Mac II starts Mac OS 8.1; the Mac Plus, the Mac II's network and the
other Pis haven't been tried on a Pi yet.

BMAtariST's own history is in its repository:
https://github.com/jhonnaker1/bmatarist/blob/main/CHANGELOG.md
