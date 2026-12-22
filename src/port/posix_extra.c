/*
 * posix_extra.c - POSIX functions Basilisk II's ExtFS uses that
 * circle-newlib lacks.
 *
 * ExtFS (src/port/ii/extfs_ii.cpp) shows a folder on the SD card as a disk
 * on the Mac's desktop:
 *
 * rmdir(): it removes folders. FatFs's f_unlink(), which unlink() is,
 * removes empty folders too.
 * utime(): it sets a file's dates when the Mac does. It is made of
 * circle-newlib's utimes() (src/patches/newlib_file_times_patch.diff),
 * which sets the modification date, the one stat() gives back. From
 * BMAtariST.
 * access(): it checks a file is there.
 * creat(): it makes new files.
 *
 * The PC simulator (tools/hostsim) has the C library's own instead.
 *
 * This file is part of BMMacintosh, a bare metal 68k Macintosh emulator for
 * the Raspberry Pi. See LICENSE for licensing details.
 */

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <utime.h>

/* circle-newlib's MAX_OPEN_FILES */
#define OPEN_FILES 20

int rmdir(const char *path)
{
	return unlink(path);
}

int utime(const char *path, const struct utimbuf *times)
{
	struct timeval tv[2];
	int fd;
	/* The Mac may set the date of a file it still has open. FatFs dates a
	   file that was written to when it is closed, which would undo it,
	   unless it is synced first. */
	for (fd = 3; fd < 3 + OPEN_FILES; fd++)
		fsync(fd);
	if (times == NULL)
		return utimes(path, NULL);
	tv[0].tv_sec = times->actime;
	tv[1].tv_sec = times->modtime;
	tv[0].tv_usec = tv[1].tv_usec = 0;
	return utimes(path, tv);
}

int access(const char *path, int mode)
{
	struct stat st;
	(void) mode;
	return stat(path, &st);
}

int creat(const char *path, mode_t mode)
{
	return open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);
}
