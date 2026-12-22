/*
 * screen_capture.h - PNG captures of the Mac's screen (screen_capture.c).
 *
 * The request functions for the web UI are from BMA800XL's
 * screen_capture_request.h.
 *
 * This file is part of BMMacintosh, a bare metal 68k Macintosh emulator for
 * the Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMMAC_SCREEN_CAPTURE_H
#define BMMAC_SCREEN_CAPTURE_H

/* "000001-mac-ii.png", with the machine's name. */
#define BMMAC_CAPTURE_NUMBER_WIDTH 6
#define BMMAC_CAPTURE_NUMBER_MAX 999999U
#define BMMAC_CAPTURE_LABEL_MAX 40
#define BMMAC_CAPTURE_FILENAME_MAX \
	(BMMAC_CAPTURE_NUMBER_WIDTH + 1 + BMMAC_CAPTURE_LABEL_MAX + 4)

#ifdef __cplusplus
extern "C" {
#endif

/* The key (Shift+F12): a capture before the next frame. */
void bmmac_capture_key(void);
/* Between frames, and while a menu waits: takes the captures asked for. */
void bmmac_do_captures(void);

/* For the web UI, which runs on another core. Only the caller whose request
   was accepted (not 0) may collect its result; with TIMEOUT it gives up. */
enum bmmac_capture_result {
	BMMAC_CAPTURE_PENDING, BMMAC_CAPTURE_SAVED,
	BMMAC_CAPTURE_FAILED, BMMAC_CAPTURE_TIMED_OUT
};
int bmmac_request_screen_capture(void);
enum bmmac_capture_result
bmmac_screen_capture_result(char name[BMMAC_CAPTURE_FILENAME_MAX], int timeout);

#ifdef __cplusplus
}
#endif

#endif
