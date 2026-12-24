/*
 * cpu_test.cpp - checks the Mac II's 68k instructions that Basilisk II's
 * CPU core got wrong before macemu f86d477a, with the results Motorola's
 * M68000 Family Programmer's Reference Manual gives.
 * Needs no ROM. run_tests.sh runs it; ./build/cpu_test prints what fails.
 *
 * BMMacintosh is free software under the GNU GPL version 3 or later.
 */
#include "sysdeps.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_emulation.h"
#include "main.h"
#include "emul_op.h"
#include "m68k.h"
#include "memory.h"
#include "readcpu.h"
#include "newcpu.h"
#include "fpu/fpu.h"

/* What the CPU core needs of the rest of Basilisk II. */
int CPUType = 4, FPUType = 1;
bool CPUIs68060 = false, TwentyFourBitAddressing = false;
uint32 InterruptFlags = 0;
int32 emulated_ticks = 1000000;
uintptr mac_memory_size;
uint16 ROMVersion = 0x067c;
void cpu_do_check_ticks(void) { emulated_ticks = 1000000; }
uae_u32 mac_stray_access(const void *, int) { return 0; }
void EmulOp(uint16, M68kRegisters *) {}
void idle_resume(void) {}
B2_mutex *B2_create_mutex(void) { return 0; }
void B2_lock_mutex(B2_mutex *) {}
void B2_unlock_mutex(B2_mutex *) {}
void B2_delete_mutex(B2_mutex *) {}
void QuitEmulator(void) { exit(1); }

enum { RAM = 1 << 20, CODE = 0x8000, A = 0x20000, B = 0x20010 };
static int s_checks, s_failed;

static void check(const char *what, uint32_t got, uint32_t expected)
{
	s_checks++;
	if (got != expected) {
		s_failed++;
		printf("%s: %08x, not %08x\n", what, (unsigned)got, (unsigned)expected);
	}
}

/* Runs the instruction of the words given (up to 4) at CODE. */
static void run(int words, unsigned w0, unsigned w1 = 0, unsigned w2 = 0, unsigned w3 = 0)
{
	const unsigned w[4] = { w0, w1, w2, w3 };
	for (int i = 0; i < 4; i++)
		put_word(CODE + i * 2, i < words ? w[i] : 0x4e71);
	m68k_setpc(CODE);
	(*cpufunctbl[w0])(w0);
	MakeSR();
}

static uint32_t &d(int n) { return (uint32_t &)m68k_dreg(regs, n); }
static uint32_t &a(int n) { return (uint32_t &)m68k_areg(regs, n); }
static uint32_t pc(void) { return m68k_getpc(); }

static void cas(void)
{
	/* CAS.B D1,D2,(A0): a failed compare changes D1's low byte only. */
	a(0) = A; put_long(A, 0xc6000000); d(1) = 0x12345678; d(2) = 0x55;
	run(2, 0x0ad0, 0x0081);
	check("CAS.B fails, Dc", d(1), 0x123456c6);
	check("CAS.B fails, memory", get_long(A), 0xc6000000);
	a(0) = A; put_long(A, 0xc6000000); d(1) = 0x123456c6; d(2) = 0x55;
	run(2, 0x0ad0, 0x0081);
	check("CAS.B succeeds, memory", get_long(A), 0x55000000);
	a(0) = A; put_long(A, 0xaa790000); d(1) = 0x12345678;
	run(2, 0x0cd0, 0x0081);
	check("CAS.W fails, Dc", d(1), 0x1234aa79);

	/* CAS2.L D1:D2,D3:D4,(A0):(A1) */
	a(0) = A; a(1) = B; put_long(A, 1); put_long(B, 2);
	d(1) = 1; d(2) = 2; d(3) = 0x33333333; d(4) = 0x44444444;
	run(3, 0x0efc, 0x80c1, 0x9102);
	check("CAS2.L succeeds, first", get_long(A), 0x33333333);
	check("CAS2.L succeeds, second", get_long(B), 0x44444444);
	put_long(A, 1); put_long(B, 9);
	d(1) = 1; d(2) = 2; d(3) = 0x33333333; d(4) = 0x44444444;
	run(3, 0x0efc, 0x80c1, 0x9102);
	check("CAS2.L fails, Dc2", d(2), 9);
	check("CAS2.L fails, Du1", d(3), 0x33333333);
	check("CAS2.L fails, Du2", d(4), 0x44444444);
	check("CAS2.L fails, first", get_long(A), 1);
	put_long(A, 0x00010000); put_long(B, 0x00020000);
	d(1) = 0xffff0001; d(2) = 0xffff0002; d(3) = 0x3333; d(4) = 0x4444;
	run(3, 0x0cfc, 0x80c1, 0x9102);
	check("CAS2.W succeeds, first", get_long(A), 0x33330000);
	check("CAS2.W succeeds, second", get_long(B), 0x44440000);
}

static void moves(void)
{
	/* MOVES.L (4,A0),D1 and (4,A0,D0.L),D1: the words both ways read. */
	regs.s = 1;
	a(0) = A; d(0) = 0; put_long(A + 4, 0x12345678);
	run(3, 0x0ea8, 0x1000, 0x0004);
	check("MOVES.L (d16,An), data", d(1), 0x12345678);
	check("MOVES.L (d16,An), PC", pc(), CODE + 6);
	d(1) = 0;
	run(3, 0x0eb0, 0x1000, 0x0804);
	check("MOVES.L (d8,An,Xn), data", d(1), 0x12345678);
	check("MOVES.L (d8,An,Xn), PC", pc(), CODE + 6);
	d(1) = 0x9abcdef0;
	run(3, 0x0eb0, 0x1800, 0x0804);
	check("MOVES.L to (d8,An,Xn), memory", get_long(A + 4), 0x9abcdef0);
	check("MOVES.L to (d8,An,Xn), PC", pc(), CODE + 6);
}

static void bitfields(void)
{
	/* A field in a register goes on from bit 0 to bit 31. */
	d(0) = 0x5000000a;
	run(2, 0xe9c0, 0x1708);         /* BFEXTU D0{28:8},D1 */
	check("BFEXTU D0{28:8}", d(1), 0xa5);
	run(2, 0xebc0, 0x1708);         /* BFEXTS D0{28:8},D1 */
	check("BFEXTS D0{28:8}", d(1), 0xffffffa5);
	d(1) = 0x3c; d(0) = 0x12345678;
	run(2, 0xefc0, 0x1708);         /* BFINS D1,D0{28:8} */
	check("BFINS D1,D0{28:8}", d(0), 0xc2345673);
	run(2, 0xeec0, 0x0708);         /* BFSET D0{28:8} */
	check("BFSET D0{28:8}", d(0), 0xf234567f);
	d(0) = 0x12345678;
	run(2, 0xe9c0, 0x1208);         /* BFEXTU D0{8:8},D1 */
	check("BFEXTU D0{8:8}", d(1), 0x34);
	/* BFINS sets Z from the bits inserted, not the whole register. */
	d(1) = 0xffffff00; d(0) = 0xffffffff;
	run(2, 0xefc0, 0x1208);         /* BFINS D1,D0{8:8} */
	check("BFINS D1,D0{8:8}", d(0), 0xff00ffff);
	check("BFINS of zeros, Z", regs.sr & 0xc, 4);
}

/* The double in FP2 after FPn = dst, FP1 = src, and opmode on FP1,FP2. */
static double fop(int opmode, double src, double dst)
{
	uint64_t bits;
	a(0) = A;
	memcpy(&bits, &src, 8); put_long(A, bits >> 32); put_long(A + 4, (uint32_t)bits);
	run(2, 0xf210, 0x5480);         /* FMOVE.D (A0),FP1 */
	memcpy(&bits, &dst, 8); put_long(A, bits >> 32); put_long(A + 4, (uint32_t)bits);
	run(2, 0xf210, 0x5500);         /* FMOVE.D (A0),FP2 */
	run(2, 0xf200, 0x0500 | opmode);
	run(2, 0xf210, 0xa800);         /* FMOVE.L FPSR,(A0) */
	d(7) = get_long(A);
	run(2, 0xf210, 0x7500);         /* FMOVE.D FP2,(A0) */
	bits = (uint64_t)get_long(A) << 32 | get_long(A + 4);
	memcpy(&src, &bits, 8);
	return src;
}

static void check_fpu(const char *what, double got, double expected)
{
	s_checks++;
	if (got != expected || signbit(got) != signbit(expected)) {
		s_failed++;
		printf("%s: %.17g, not %.17g\n", what, got, expected);
	}
}

static void floats(void)
{
	check_fpu("FSCALE 1.5 by 4", fop(0x26, 4, 1.5), 24);
	check_fpu("FSCALE -3 by -1.9", fop(0x26, -1.9, -3), -1.5);
	check_fpu("FSCALE 1 by 2000", fop(0x26, 2000, 1), INFINITY);
	check_fpu("FSCALE 1 by -2000", fop(0x26, -2000, 1), 0);
	check_fpu("FSCALE 1.5 by 16384", fop(0x26, 16384, 1.5), INFINITY);
	check_fpu("FSCALE 1 by 1e10", fop(0x26, 1e10, 1), INFINITY);
	check_fpu("FSCALE 1 by -1e10", fop(0x26, -1e10, 1), 0);
	check_fpu("FINT 2.5", fop(0x01, 2.5, 0), 2);
	check("FINT 2.5, inexact", d(7) & 0x208, 0x208);
	check_fpu("FINT -1.5", fop(0x01, -1.5, 0), -2);
	check_fpu("FINT 1e10", fop(0x01, 1e10, 0), 1e10);
	check_fpu("FINTRZ -1.5", fop(0x03, -1.5, 0), -1);
	check_fpu("FMOD 7 by 3", fop(0x21, 3, 7), 1);
	check_fpu("FSGLDIV 1 by 3", fop(0x24, 3, 1), 1.0f / 3);
	check_fpu("FDADD 1 and 2 (68040)", fop(0x66, 1, 2), 3);
}

int main(void)
{
	uint8 *mem = (uint8 *)calloc(1, RAM + 65536);
	MEMBaseDiff = (uintptr)mem;
	mac_memory_size = RAM;
	RAMBaseHost = mem;
	RAMSize = RAM;
	ROMBaseHost = mem + 0x1000;
	Init680x0();
	m68k_reset();
	cas();
	moves();
	bitfields();
	floats();
	printf("%d checks, %d failed\n", s_checks, s_failed);
	return s_failed != 0;
}
