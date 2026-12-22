/*
 * test_sdfs.c - tests src/sdcard/sd_fs_fatfs.c, the file access the Mac II's
 * and Power Mac's disk images and the web UI use on the Pi, on the PC.
 *
 * It runs on Circle's FatFs (patched for exFAT and fast seek), on a disk
 * in a sparse file: FAT32 as the SD card, then exFAT as a USB stick. It
 * checks that
 *
 *   - a fragmented image reads and writes right with a map of its clusters
 *     (fast seek), and seeks in it don't read the disk;
 *   - a file with a map still grows, by a write or a seek past its end;
 *   - an exFAT file over 4 GB has its real size, and its data is reached.
 *
 * Run: ./run_tests.sh
 */

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <ff.h>
#include <diskio.h>

#include "../../src/sdcard/sd_fs.h"

/* ---- The disk ----------------------------------------------------------- */

#define SECTOR 512
#define DISK_SECTORS (16u * 1024 * 1024)        /* 8 GB, sparse */

static int disk_fd;
static unsigned disk_reads;

const char *circle_get_disk_volume(void) { return "SD"; }

DSTATUS disk_initialize(BYTE pdrv) { return pdrv == 0 ? 0 : STA_NOINIT; }
DSTATUS disk_status(BYTE pdrv) { return pdrv == 0 ? 0 : STA_NOINIT; }

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
	(void) pdrv;
	disk_reads++;
	return pread(disk_fd, buff, count * SECTOR, (off_t) sector * SECTOR)
	    == (ssize_t) (count * SECTOR) ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
	(void) pdrv;
	return pwrite(disk_fd, buff, count * SECTOR, (off_t) sector * SECTOR)
	    == (ssize_t) (count * SECTOR) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
	(void) pdrv;
	if (cmd == GET_SECTOR_COUNT)
		*(LBA_t *) buff = DISK_SECTORS;
	else if (cmd == GET_BLOCK_SIZE)
		*(DWORD *) buff = 1;
	else if (cmd == GET_SECTOR_SIZE)
		*(WORD *) buff = SECTOR;
	return RES_OK;
}

DWORD get_fattime(void) { return (DWORD) (2026 - 1980) << 25 | 12u << 21 | 21u << 16; }
void *ff_memalloc(UINT size) { return malloc(size); }
void ff_memfree(void *block) { free(block); }
int ff_mutex_create(int vol) { (void) vol; return 1; }
void ff_mutex_delete(int vol) { (void) vol; }
int ff_mutex_take(int vol) { (void) vol; return 1; }
void ff_mutex_give(int vol) { (void) vol; }

/* ---- The tests ---------------------------------------------------------- */

static const char *fs_name;
static int failed;

static void check(int ok, const char *what)
{
	printf("%s  %s: %s\n", ok ? "PASS" : "FAIL", fs_name, what);
	if (!ok)
		failed++;
}

/* Sector N's data: N all through it, so that a sector read from the wrong
   place shows. */
static void fill(uint32_t *buf, uint32_t n)
{
	for (unsigned i = 0; i < SECTOR / 4; i++)
		buf[i] = n * 2654435761u + i;
}

static int sector_is(sd_file *f, uint64_t pos, uint32_t n)
{
	uint32_t got[SECTOR / 4], want[SECTOR / 4];
	unsigned count = 0;
	fill(want, n);
	return sd_seek(f, pos) == SD_OK && sd_read(f, got, SECTOR, &count) == SD_OK
	    && count == SECTOR && memcmp(got, want, SECTOR) == 0;
}

static int put_sector(sd_file *f, uint32_t n)
{
	uint32_t buf[SECTOR / 4];
	fill(buf, n);
	return sd_write(f, buf, SECTOR) == SD_OK;
}

/* An 8 MB image in pieces of 32 KB, another file's between them: 256
   fragments, more than the map's first try has room for. */
#define IMAGE_SECTORS (8u * 2048)

static void make_fragmented(const char *path)
{
	sd_file *a = sd_open(path, SD_WRITE), *b = sd_open("/other.bin", SD_WRITE);
	int ok = a != NULL && b != NULL;
	for (uint32_t n = 0; ok && n < IMAGE_SECTORS; n++) {
		ok = put_sector(a, n);
		if (ok && n % 64 == 63)
			for (uint32_t k = 0; ok && k < 64; k++)
				ok = put_sector(b, 0x40000000 + n + k);
	}
	ok = ok && sd_close(a) == SD_OK && sd_close(b) == SD_OK;
	check(ok, "a fragmented 8 MB image is made");
}

static void test_fast_seek(void)
{
	const char *path = "/disk.hda";
	uint32_t n = 12345;
	unsigned reads, before;
	int ok = 1;
	sd_info info;

	make_fragmented(path);
	sd_file *f = sd_open(path, SD_UPDATE);
	if (f == NULL) {
		check(0, "the image opens");
		return;
	}
	before = disk_reads;
	sd_seek(f, 0);
	check(disk_reads > before, "the first seek reads where the file is");

	/* Seeks to all over the image, each one's sector read: one disk read
	   each, none for the way there. */
	before = disk_reads;
	for (int i = 0; ok && i < 2000; i++) {
		n = (n * 1103515245u + 12345) % IMAGE_SECTORS;
		ok = sector_is(f, (uint64_t) n * SECTOR, n);
	}
	reads = disk_reads - before;
	check(ok, "2000 sectors read from all over it are right");
	printf("      %u disk reads for them\n", reads);
	check(reads <= 2000, "seeks don't read the disk");

	/* Written in place. */
	for (uint32_t k = 0; ok && k < IMAGE_SECTORS; k += 97)
		ok = sd_seek(f, (uint64_t) k * SECTOR) == SD_OK && put_sector(f, k + 0x1000000);
	for (uint32_t k = 0; ok && k < IMAGE_SECTORS; k++)
		ok = sector_is(f, (uint64_t) k * SECTOR, k % 97 == 0 ? k + 0x1000000 : k);
	check(ok && sd_size(f) == (uint64_t) IMAGE_SECTORS * SECTOR,
	      "sectors written in place are right, and the others kept");

	/* It grows: a write that starts inside it and one after a seek past
	   its end. */
	uint32_t two[SECTOR / 2];
	fill(two, 1);
	fill(two + SECTOR / 4, 2);
	ok = sd_seek(f, (uint64_t) (IMAGE_SECTORS - 1) * SECTOR) == SD_OK
	    && sd_write(f, two, sizeof two) == SD_OK
	    && sd_size(f) == (uint64_t) (IMAGE_SECTORS + 1) * SECTOR;
	check(ok, "a write past its end makes it longer");
	ok = sd_seek(f, (uint64_t) (IMAGE_SECTORS + 4096) * SECTOR) == SD_OK && put_sector(f, 3)
	    && sd_size(f) == (uint64_t) (IMAGE_SECTORS + 4097) * SECTOR;
	check(ok && sd_close(f) == SD_OK, "a seek past its end and a write too");

	f = sd_open(path, SD_READ);
	ok = f != NULL && sector_is(f, (uint64_t) (IMAGE_SECTORS + 4096) * SECTOR, 3)
	    && sector_is(f, (uint64_t) IMAGE_SECTORS * SECTOR, 2)
	    && sector_is(f, (uint64_t) (IMAGE_SECTORS - 1) * SECTOR, 1)
	    && sector_is(f, (uint64_t) 5000 * SECTOR, 5000);
	check(ok, "opened again, it is all there");
	/* As the end of a disk image is read. */
	unsigned got = 1;
	char byte;
	ok = f != NULL && sd_seek(f, sd_size(f)) == SD_OK && sd_read(f, &byte, 1, &got) == SD_OK
	    && got == 0;
	check(ok, "and it ends where it should");
	if (f != NULL)
		sd_close(f);

	/* The other modes, and the date. */
	f = sd_open(path, SD_APPEND);
	ok = f != NULL && put_sector(f, 4) && sd_close(f) == SD_OK;
	f = sd_open(path, SD_READ);
	ok = ok && f != NULL && sector_is(f, (uint64_t) (IMAGE_SECTORS + 4097) * SECTOR, 4);
	check(ok, "SD_APPEND adds to it");
	if (f != NULL)
		sd_close(f);
	sd_time t = {1999, 12, 31, 23, 58, 56};
	ok = sd_set_mtime(path, &t) == SD_OK && sd_stat_info(path, &info) == SD_OK
	    && memcmp(&info.mtime, &t, sizeof t) == 0;
	check(ok, "its date is set and read back");
}

static void test_over_4gb(void)
{
	const char *path = "/big.hda";
	const uint64_t five = (uint64_t) 5 << 30;
	uint64_t size = 0;
	sd_file *f = sd_open(path, SD_WRITE);
	int ok = f != NULL && put_sector(f, 7) && sd_seek(f, five) == SD_OK && put_sector(f, 8)
	    && sd_close(f) == SD_OK;
	check(ok, "a file of 5 GB is made");
	check(sd_stat(path, &size, NULL) == SD_OK && size == five + SECTOR, "its size isn't wrapped");
	f = sd_open(path, SD_READ);
	ok = f != NULL && sd_size(f) == five + SECTOR && sector_is(f, 0, 7) && sector_is(f, five, 8)
	    && sector_is(f, 0, 7);
	check(ok, "its start and its end are read");
	if (f != NULL)
		sd_close(f);
	sd_unlink(path);
}

static void test_fs(const char *name, BYTE format, BYTE type)
{
	static BYTE work[65536];
	FATFS fs;
	MKFS_PARM parm = {format, 0, 0, 0, 32768};
	fs_name = name;
	if (ftruncate(disk_fd, 0) != 0 || ftruncate(disk_fd, (off_t) DISK_SECTORS * SECTOR) != 0
	    || f_mkfs("SD:", &parm, work, sizeof work) != FR_OK
	    || f_mount(&fs, "SD:", 1) != FR_OK || fs.fs_type != type) {
		check(0, "the disk is made");
		return;
	}
	test_fast_seek();
	if (type == FS_EXFAT)
		test_over_4gb();
	f_mount(NULL, "SD:", 0);
}

int main(int argc, char **argv)
{
	disk_fd = argc > 1 ? open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0644) : -1;
	if (disk_fd < 0) {
		fprintf(stderr, "usage: %s DISK-FILE\n", argv[0]);
		return 1;
	}
	test_fs("FAT32", FM_FAT32, FS_FAT32);
	test_fs("exFAT", FM_EXFAT, FS_EXFAT);
	close(disk_fd);
	printf(failed ? "%d sdfs test(s) failed.\n" : "All sdfs tests passed.\n", failed);
	return failed > 0;
}
