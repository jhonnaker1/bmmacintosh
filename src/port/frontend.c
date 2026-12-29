/*
 * frontend.c - the frame loop's half that both of BMMacintosh's emulators
 * share.
 *
 * On top of the Circle kernel's services (src/host.h): the display (the
 * Mac's screen copied to it each frame, its size and aspect), pacing (each
 * frame on a display refresh when the display runs at the Mac's 60.15 Hz,
 * or close to it, which keeps scrolling smooth; a timer otherwise), the
 * sound output, the keyboard, mouse and gamepads, the disk activity light,
 * the menu, and the web UI's requests. The emulators (src/port/ii/ and
 * src/port/plus/) run the Mac a frame at a time and call bmmac_frame()
 * after each.
 *
 * From BMAtariST's platform.c, audio.c and gui_event.c.
 *
 * This file is part of BMMacintosh, a bare metal 68k Macintosh emulator for
 * the Raspberry Pi. See LICENSE for licensing details.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../host.h"
#include "bmmac.h"
#include "osd.h"
#include "screen_capture.h"

/* ---- Settings ------------------------------------------------------------- */

const char *bmmac_sd_root(void)
{
	return host_option("root", "/");
}

void bmmac_card_path(char *path, unsigned size, const char *dir, const char *name)
{
	const char *root = bmmac_sd_root();
	size_t len = strlen(root);
	snprintf(path, size, "%s%s%s%s%s", root, len > 0 && root[len - 1] == '/' ? "" : "/",
	         dir, dir[0] ? "/" : "", name);
}

int bmmac_setting_on(const char *name, int default_value)
{
	const char *value = host_option(name, NULL);
	if (value == NULL || *value == '\0')
		return default_value;
	return strcmp(value, "1") == 0 || strcmp(value, "on") == 0
	    || strcmp(value, "yes") == 0 || strcmp(value, "true") == 0;
}

int bmmac_save_setting(const char *name, const char *value)
{
	if (host_option_set(name, value) && host_options_save())
		return TRUE;
	printf("BMMacintosh: cannot save %s= in bmmac.cfg\n", name);
	return FALSE;
}

const char *bmmac_machine_text(void)
{
	return emu_machine_text();
}

/* ---- Video ------------------------------------------------------------------- */

static uint16_t *fb_pixels;
static int fb_pitch_px;
static int osd_view;

static double refresh_rate = 60.0;
static int vsync_lock;

uint16_t *bmmac_framebuffer(int *pitch_px)
{
	*pitch_px = fb_pitch_px;
	return fb_pixels;
}

static void clear_framebuffer(void)
{
	int y;
	for (y = 0; y < BMMAC_FB_H; y++)
		memset(fb_pixels + y * fb_pitch_px, 0, BMMAC_FB_W * 2);
}

static void apply_view(void)
{
	int w, h;
	double aspect;
	if (osd_view) {
		host_video_set_view(0, 0, 640, 460, 640.0 / 460.0);
		return;
	}
	emu_screen_view(&w, &h, &aspect);
	host_video_set_view(0, 0, w, h, aspect * host_option_double("aspect", 1.0));
}

void bmmac_osd_view(int on)
{
	osd_view = on;
	if (!on)
		clear_framebuffer();
	apply_view();
	if (!on)
		emu_screen_copy(fb_pixels, fb_pitch_px, TRUE);
}

void bmmac_screen_changed(void)
{
	if (fb_pixels == NULL || osd_view)
		return;
	clear_framebuffer();
	apply_view();
	emu_screen_copy(fb_pixels, fb_pitch_px, TRUE);
}

static void measure_refresh_rate(void)
{
	enum { SKIP = 3, COUNT = 20 };
	double start = 0.0, rate;
	int i;
	for (i = 0; i < SKIP + COUNT; i++) {
		host_video_present(TRUE);
		if (i == SKIP - 1)
			start = host_time();
	}
	rate = COUNT / (host_time() - start);
	if (rate > 20.0 && rate < 250.0)
		refresh_rate = rate;
	printf("BMMacintosh: display refresh rate %.3f Hz\n", refresh_rate);
}

static void update_sync_mode(void)
{
	const char *mode = host_option("vsync", "auto");
	double rate = emu_frame_rate();
	if (strcmp(mode, "off") == 0 || strcmp(mode, "0") == 0)
		vsync_lock = FALSE;
	else if (strcmp(mode, "on") == 0 || strcmp(mode, "1") == 0)
		vsync_lock = TRUE;
	else {
		double ratio = refresh_rate / rate;
		vsync_lock = ratio > 0.98 && ratio < 1.02;
	}
	printf("BMMacintosh: display %.2f Hz, Mac %.2f Hz, %s\n", refresh_rate, rate,
	       vsync_lock ? "synchronised to the display" : "timer paced");
}

double bmmac_refresh_rate(void)
{
	return refresh_rate;
}

int bmmac_vsync_locked(void)
{
	return vsync_lock;
}

void bmmac_video_settings_changed(void)
{
	if (fb_pixels == NULL)
		return;
	update_sync_mode();
	clear_framebuffer();
	apply_view();
}

void bmmac_display_mode_changed(void)
{
	/* Where the host can set the video mode (the Pi 4 and 5), the display
	   runs at the Mac's rate. */
	if (host_display_match_rate(emu_frame_rate()))
		measure_refresh_rate();
	update_sync_mode();
	host_sound_close();
	bmmac_sound_rate();
	apply_view();
}

/* ---- Sound ------------------------------------------------------------------- */

#define AO_RATE 48000

static unsigned out_rate;            /* 0: no sound */
static unsigned out_latency;         /* frames */
static int sound_opened;
static int16_t silence[2048 * 2];
static int volume = -1;              /* 0-100, -1 until read */

int bmmac_volume(void)
{
	if (volume < 0) {
		volume = host_option_int("volume", 100);
		if (volume < 0)
			volume = 0;
		if (volume > 100)
			volume = 100;
	}
	return volume;
}

void bmmac_set_volume(int v)
{
	char text[8];
	volume = v < 0 ? 0 : v > 100 ? 100 : v;
	snprintf(text, sizeof text, "%d", volume);
	bmmac_save_setting("volume", text);
}

/* Opens the output the first time: 48 kHz where it can be (the Pi 4 and
   5's HDMI), 44.1 kHz on the Pi Zero to 3, whose VideoCore plays at that
   rate. The latency is asked for in 44.1 kHz frames (host.h). */
unsigned bmmac_sound_rate(void)
{
	unsigned ms, block;
	if (sound_opened)
		return out_rate;
	sound_opened = TRUE;
	if (!bmmac_setting_on("sound", TRUE))
		return out_rate = 0;
	ms = (unsigned) host_option_int("audio_buffer_ms", 60);
	if (ms < 20)
		ms = 20;
	if (ms > 500)
		ms = 500;
	/* Three blocks at least, the output's (the Pi 5's HDMI takes 32 ms
	   at a time) or the Mac's (the Mac II and Power Mac make 43 ms at a
	   time), whichever is bigger: the sound is kept half the latency
	   ahead, which must hold more than one, or the output runs dry while
	   the Mac makes the next. */
	block = host_sound_block_frames();
	if (emu_sound_block() > block)
		block = emu_sound_block();
	if (ms < block * 3 * 1000 / AO_RATE + 1)
		ms = block * 3 * 1000 / AO_RATE + 1;
	out_rate = host_sound_open(AO_RATE, 2, 44100 * ms / 1000);
	out_latency = (out_rate ? out_rate : AO_RATE) * ms / 1000;
	if (out_rate == 0)
		printf("BMMacintosh: no sound\n");
	return out_rate;
}

/* ---- Sound diagnostics: sound_test=1, and the log's figures ---- */

/* With sound_test=1 in cmdline.txt, the first TONE_SECONDS after the sound
   opens are a 440 Hz tone in place of the Mac's sound (and its silence),
   through the same path: a clean tone puts a fault on the emulator's side,
   a harsh one on the output's. */
#define TONE_SECONDS 8
static long tone_left = -1;          /* frames; -1 until read */
static unsigned tone_phase;          /* 16.16 fixed point, of a 64 step table */

static int tone_on(void)
{
	if (tone_left < 0)
		tone_left = host_option_int("sound_test", 0) ? (long) AO_RATE * TONE_SECONDS : 0;
	return tone_left > 0;
}

/* N stereo frames of the tone into OUT. */
static void tone_frames(int16_t *out, unsigned n)
{
	static const int16_t sine[64] = {
		0, 784, 1561, 2322, 3061, 3771, 4445, 5075, 5657, 6184, 6652, 7055,
		7391, 7656, 7846, 7961, 8000, 7961, 7846, 7656, 7391, 7055, 6652, 6184,
		5657, 5075, 4445, 3771, 3061, 2322, 1561, 784, 0, -784, -1561, -2322,
		-3061, -3771, -4445, -5075, -5657, -6184, -6652, -7055, -7391, -7656, -7846, -7961,
		-8000, -7961, -7846, -7656, -7391, -7055, -6652, -6184, -5657, -5075, -4445, -3771,
		-3061, -2322, -1561, -784
	};
	/* 440 Hz: 64 steps a cycle, 440 * 64 / rate steps a frame. */
	unsigned step = (unsigned) ((440ull * 64 << 16) / (out_rate ? out_rate : AO_RATE)), i;
	for (i = 0; i < n; i++) {
		/* Between the table's steps, linearly. */
		int a = sine[(tone_phase >> 16) & 63], b = sine[((tone_phase >> 16) + 1) & 63];
		int16_t s = (int16_t) (a + (((b - a) * (int) (tone_phase & 0xffff)) >> 16));
		out[i * 2] = out[i * 2 + 1] = s;
		tone_phase += step;
	}
	tone_left -= n;
}

/* Every 10 s in the log: frames written a second, what was dropped (no
   room) and stretched (running dry), and the queue's lowest and highest. */
static struct {
	double since;
	unsigned long written, dropped, silence, stretched, chunks, empty;
	unsigned low, high;
	double rate_low, rate_high;    /* the squeeze or stretch */
} st = {0.0, 0, 0, 0, 0, 0, 0, ~0u, 0, 9.0, 0.0};

static void sound_seen(unsigned used)
{
	if (used < st.low)
		st.low = used;
	if (used > st.high)
		st.high = used;
	if (used == 0)
		st.empty++;
}

static void sound_report(void)
{
	double now = host_time(), span;
	if (out_rate == 0)
		return;
	if (st.since == 0.0) {
		st.since = now;
		return;
	}
	span = now - st.since;
	if (span < 10.0)
		return;
	printf("BMMacintosh: sound: %.0f frames a second (%u wanted), %lu dropped, %lu of silence, "
	       "%lu of %lu blocks stretched, queue %u to %u of %u frames, empty %lu times, "
	       "rate %+.2f%% to %+.2f%%\n",
	       st.written / span, out_rate, st.dropped, st.silence, st.stretched, st.chunks,
	       st.low == ~0u ? 0 : st.low, st.high, out_latency, st.empty,
	       st.rate_high > 0.0 ? (1.0 / st.rate_high - 1.0) * 100.0 : 0.0,
	       st.rate_high > 0.0 ? (1.0 / st.rate_low - 1.0) * 100.0 : 0.0);
	memset(&st, 0, sizeof st);
	st.low = ~0u;
	st.rate_low = 9.0;
	st.since = now;
}

/* N stereo frames to the output, at the volume. */
static void write_frames(const int16_t *samples, unsigned n)
{
	static int16_t scaled[1024 * 2];
	int v = bmmac_volume();
	st.written += n;
	if (v >= 100) {
		host_sound_write(samples, n);
		return;
	}
	while (n > 0) {
		unsigned chunk = n > 1024 ? 1024 : n, i;
		for (i = 0; i < chunk * 2; i++)
			scaled[i] = (int16_t) (samples[i] * v / 100);
		host_sound_write(scaled, chunk);
		samples += chunk * 2;
		n -= chunk;
	}
}

unsigned bmmac_sound_wanted(void)
{
	unsigned free_frames, used;
	if (out_rate == 0)
		return 0;
	free_frames = host_sound_free_frames();
	used = free_frames < out_latency ? out_latency - free_frames : 0;
	return used < out_latency / 2 ? out_latency / 2 - used : 0;
}

void bmmac_feed_silence(void)
{
	unsigned frames;
	if (out_rate == 0)
		return;
	frames = host_sound_free_frames();
	sound_seen(frames < out_latency ? out_latency - frames : 0);
	if (frames > out_latency / 2) {
		frames -= out_latency / 2;
		while (frames > 0) {
			unsigned n = frames > 2048 ? 2048 : frames;
			if (tone_on()) {
				static int16_t tone[2048 * 2];
				tone_frames(tone, n);
				write_frames(tone, n);
			} else {
				host_sound_write(silence, n);
				st.written += n;
				st.silence += n;
			}
			frames -= n;
		}
	}
}

#define PLAY_CHUNK 512

/* N stereo frames resampled to WANT (linear interpolation, in 16.16 fixed
   point) into OUT. */
static void resample(const int16_t *in, unsigned n, int16_t *out, unsigned want)
{
	unsigned i, ch;
	for (i = 0; i < want; i++) {
		uint32_t pos = want > 1 ? (uint32_t) (((uint64_t) i * (n - 1) << 16) / (want - 1)) : 0;
		unsigned k = pos >> 16;
		int frac = (int) (pos & 0xffff);
		for (ch = 0; ch < 2; ch++) {
			int a = in[k * 2 + ch];
			int b = k + 1 < n ? in[(k + 1) * 2 + ch] : a;
			out[i * 2 + ch] = (int16_t) (a + (((b - a) * frac) >> 16));
		}
	}
}

/* Up to PLAY_CHUNK stereo frames to the output, squeezed or stretched to
   keep the buffer about half full: the Mac's 60.15 Hz locked to a 60 Hz
   display runs 0.25% fast. By the buffer's level over about a second, and
   by 0.5% at most: the Pi 5's HDMI takes 32 ms at a time, so the level
   swings by that, and steering by it as it was made the pitch waver by
   nearly 1% 31 times a second (a metallic sound). */
static void play_chunk(const int16_t *samples, unsigned n)
{
	static int16_t buf[(PLAY_CHUNK * 2 + 1) * 2];
	static double carry;   /* the fraction of a frame left over */
	static double level = -1.0;    /* the level, averaged */
	unsigned free_frames, used, want;
	free_frames = host_sound_free_frames();
	used = free_frames < out_latency ? out_latency - free_frames : 0;
	sound_seen(used);
	st.chunks++;
	if (level < 0.0 || used == 0) {
		/* Empty (starting, or the Mac stopped a while): silence to half
		   full, the gap there would be anyway, rather than a long stretch
		   to fill it. */
		unsigned pad = out_latency / 2;
		while (pad > 0) {
			unsigned m = pad > 2048 ? 2048 : pad;
			host_sound_write(silence, m);
			st.written += m;
			st.silence += m;
			pad -= m;
		}
		used = out_latency / 2;
		free_frames = out_latency - used;
		level = used;
	}
	/* Each chunk moves it 1/64 of the way: about 0.5 s at 120 chunks a
	   second. */
	level += (used - level) / 64.0;
	if (n < 2) {
		want = n;
	} else if (level < out_latency / 4) {
		/* Running dry (the emulation slower than real time, for a while:
		   the level averaged): stretched to up to twice its length, lower
		   in pitch, rather than gaps. */
		unsigned quarter = out_latency / 4;
		want = n + 1 + (unsigned) (n * (quarter - level) / quarter);
		if (want > PLAY_CHUNK * 2 + 1)
			want = PLAY_CHUNK * 2 + 1;
		carry = 0.0;
		st.stretched++;
	} else {
		double half = out_latency / 2.0;
		double error = (half - level) / half;   /* 1 empty, -1 full */
		double exact;
		if (error > 1.0)
			error = 1.0;
		if (error < -1.0)
			error = -1.0;
		exact = n * (1.0 + 0.005 * error) + carry;
		if (exact / n < st.rate_low)
			st.rate_low = exact / n;
		if (exact / n > st.rate_high)
			st.rate_high = exact / n;
		want = (unsigned) exact;
		carry = exact - want;
	}
	if (want != n) {
		resample(samples, n, buf, want);
		samples = buf;
		n = want;
	}
	if (n > free_frames) {
		st.dropped += n - free_frames;
		n = free_frames;          /* no room at all (far ahead): drop it */
	}
	if (n > 0)
		write_frames(samples, n);
}

void bmmac_sound_play(const int16_t *samples, unsigned n)
{
	if (out_rate == 0)
		return;
	while (n > 0) {
		unsigned m = n > PLAY_CHUNK ? PLAY_CHUNK : n;
		if (tone_on()) {
			static int16_t tone[PLAY_CHUNK * 2];
			tone_frames(tone, m);
			play_chunk(tone, m);
			samples += m * 2;
			n -= m;
			continue;
		}
		play_chunk(samples, m);
		samples += m * 2;
		n -= m;
	}
}

/* ---- Disk activity --------------------------------------------------------- */

static int da_enabled = -1;
static double disk_used_at = -10.0;

int bmmac_disk_activity(void)
{
	if (da_enabled < 0)
		da_enabled = host_option_int("disk_activity", 1) != 0;
	return da_enabled;
}

void bmmac_set_disk_activity(int on)
{
	da_enabled = on != 0;
}

void bmmac_disk_accessed(void)
{
	disk_used_at = host_time();
}

/* Every 10 s in the log, if a disk or the shared folder was used: how long
   the Mac waited for it. The whole Mac stands still meanwhile, as the card
   is read and written on the emulator's core. */
#define DISK_BLOCK 512
#define DISK_SLOW  0.050    /* a wait this long is counted by itself */

static struct disk_waits {
	unsigned long count, blocks, slow;     /* blocks: of one block only */
	unsigned long long bytes;
	double total, block_total, longest;
} disk_waits[DISK_WAITS];

void bmmac_disk_waited(int kind, unsigned long bytes, double start)
{
	struct disk_waits *d = &disk_waits[kind];
	double took = host_time() - start;
	d->count++;
	d->bytes += bytes;
	d->total += took;
	if (took > d->longest)
		d->longest = took;
	if (took >= DISK_SLOW)
		d->slow++;
	if (kind != DISK_SHARED && bytes <= DISK_BLOCK) {
		d->blocks++;
		d->block_total += took;
	}
}

static void disk_report(void)
{
	static const char *const names[DISK_WAITS] = { "reads", "writes", "shared folder calls" };
	static double since;
	double now = host_time(), span = now - since, total = 0.0;
	char text[500];
	int i, n = 0;
	if (since != 0.0 && span < 10.0)
		return;
	if (since == 0.0)
		span = now;
	since = now;
	text[0] = '\0';
	for (i = 0; i < DISK_WAITS; i++) {
		struct disk_waits *d = &disk_waits[i];
		if (d->count == 0)
			continue;
		total += d->total;
		n += snprintf(text + n, sizeof text - n, "%s%lu %s", n ? "; " : "", d->count, names[i]);
		if (i != DISK_SHARED)
			n += snprintf(text + n, sizeof text - n, ", %llu KB", d->bytes / 1024);
		n += snprintf(text + n, sizeof text - n, ", %.0f ms", d->total * 1000.0);
		if (i != DISK_SHARED)
			n += snprintf(text + n, sizeof text - n, " (%lu of one block, %.0f ms)",
			              d->blocks, d->block_total * 1000.0);
		n += snprintf(text + n, sizeof text - n, ", longest %.1f ms, %lu over %.0f ms",
		              d->longest * 1000.0, d->slow, DISK_SLOW * 1000.0);
	}
	if (n > 0)
		printf("BMMacintosh: disk: waited %.0f ms of %.1f s: %s\n", total * 1000.0, span, text);
	memset(disk_waits, 0, sizeof disk_waits);
}

/* The light: a small red square in the bottom right corner of the Mac's
   screen while a disk is used, and for a moment after. Returns TRUE if it
   drew (or has just stopped drawing). */
static int draw_disk_light(int w, int h)
{
	static int was_on;
	int on = bmmac_disk_activity() && host_time() - disk_used_at < 0.25;
	int x, y;
	if (!on && !was_on)
		return FALSE;
	was_on = on;
	if (!on)
		return TRUE;
	for (y = h - 10; y < h - 4; y++)
		for (x = w - 14; x < w - 4; x++)
			if (x >= 0 && y >= 0)
				fb_pixels[y * fb_pitch_px + x] = 0xf800;
	return TRUE;
}

/* ---- Input ------------------------------------------------------------------- */

static int menu_requested;
static int shift_keys;    /* held: 1 the left one, 2 the right one */
static int pad_last[HOST_PADS];

static void request_power_key(void);

static void keyboard(void)
{
	int usage, pressed;
	while (host_key_event(&usage, &pressed)) {
		int code;
		/* The power key: Shut Down (the Pi 400 sends it for Fn+F10). */
		if (usage == USAGE_POWER) {
			if (pressed)
				request_power_key();
			continue;
		}
		if (usage == KEY_MENU) {
			if (pressed && shift_keys != 0)
				bmmac_capture_key();
			else if (pressed)
				menu_requested = TRUE;
			continue;
		}
		if (usage == USAGE_LSHIFT || usage == USAGE_RSHIFT) {
			int key = usage == USAGE_LSHIFT ? 1 : 2;
			shift_keys = pressed ? shift_keys | key : shift_keys & ~key;
		}
		code = bmmac_mac_keycode(usage);
		if (code >= 0)
			emu_key(code, pressed);
	}
}

/* The mouse, and the gamepads as one: the d-pad or stick moves the pointer,
   A is the button. X is Space and Y Return, for games. Home, or Select and
   Start together, open the menu. */
static void mouse_and_pads(void)
{
	static int last_buttons = -1;
	static double pad_fx, pad_fy;
	int dx = 0, dy = 0, buttons = 0, pad;
	int mdx, mdy, mbuttons;
	if (host_mouse_read(&mdx, &mdy, &mbuttons)) {
		dx += mdx;
		dy += mdy;
		buttons |= mbuttons & 1;
	}
	for (pad = 0; pad < HOST_PADS; pad++) {
		int state = host_pad_state(pad), menu, ax, ay;
		double fx = 0.0, fy = 0.0;
		if (state < 0)
			state = 0;
		menu = (state & HOST_PAD_HOME)
		       || ((state & HOST_PAD_SELECT) && (state & HOST_PAD_START));
		if (menu && !(pad_last[pad] & 0x10000))
			menu_requested = TRUE;
		if (state & HOST_PAD_LEFT) fx -= 1.0;
		if (state & HOST_PAD_RIGHT) fx += 1.0;
		if (state & HOST_PAD_UP) fy -= 1.0;
		if (state & HOST_PAD_DOWN) fy += 1.0;
		ax = host_pad_axis(pad, 0);
		ay = host_pad_axis(pad, 1);
		if (ax >= 0 && ay >= 0) {
			double sx = (ax - 32768) / 32768.0, sy = (ay - 32768) / 32768.0;
			if (sx > 0.2 || sx < -0.2) fx += sx;
			if (sy > 0.2 || sy < -0.2) fy += sy;
		}
		/* Up to six pixels a frame (360 a second). */
		pad_fx += fx * 6.0;
		pad_fy += fy * 6.0;
		if (state & HOST_PAD_A)
			buttons |= 1;
		if ((state ^ pad_last[pad]) & HOST_PAD_X)
			emu_key(0x31, (state & HOST_PAD_X) != 0);    /* Space */
		if ((state ^ pad_last[pad]) & HOST_PAD_Y)
			emu_key(0x24, (state & HOST_PAD_Y) != 0);    /* Return */
		pad_last[pad] = (state & 0xffff) | (menu ? 0x10000 : 0);
	}
	dx += (int) pad_fx;
	dy += (int) pad_fy;
	pad_fx -= (int) pad_fx;
	pad_fy -= (int) pad_fy;
	if (dx != 0 || dy != 0 || buttons != last_buttons) {
		emu_mouse(dx, dy, buttons);
		last_buttons = buttons;
	}
}

/* ---- Requests from the web UI ------------------------------------------------ */

static volatile int request_power = -1;   /* 0 reboot, 1 power off */
static volatile int request_coldstart = FALSE;
static char autostart_path[600];
static volatile int request_autostart = FALSE;

void bmmac_request_power(int power_off)
{
	request_power = power_off ? 1 : 0;
}

static void request_power_key(void)
{
	request_power = 1;
}

void bmmac_request_coldstart(void)
{
	request_coldstart = TRUE;
}

/* Called by the web UI ("start this file"), on core 0: the emulator takes
   it up between frames (handle_requests()). One at a time. */
void emu_autostart_interrupt(const char *path)
{
	if (request_autostart)
		return;
	snprintf(autostart_path, sizeof autostart_path, "%s", path);
	__sync_synchronize();
	request_autostart = TRUE;
}

int bmmac_pending_requests(void)
{
	return request_power >= 0 || request_coldstart || request_autostart;
}

static void sync_files(void)
{
	int fd;
	fflush(NULL);
	for (fd = 3; fd < 30; fd++)
		fsync(fd);
}

static void power(int off)
{
	printf("%s\n", off ? "Shutting down" : "Rebooting");
	emu_sync_disks();
	sync_files();
	if (off)
		host_power_off();
	else
		host_reboot();
}

static void handle_requests(void)
{
	if (request_autostart) {
		__sync_synchronize();
		printf("Web UI: starting %s\n", autostart_path);
		emu_autostart(autostart_path);
		request_autostart = FALSE;
	}
	if (request_coldstart) {
		request_coldstart = FALSE;
		printf("Web UI: restart\n");
		emu_cold_reset();
	}
	if (request_power >= 0) {
		int off = request_power;
		request_power = -1;
		power(off);
	}
}

static double last_sync_time;

void bmmac_idle(void)
{
	double now = host_time();
	bmmac_feed_silence();
	if (now - last_sync_time >= 1.0) {
		last_sync_time = now;
		emu_sync_disks();
		sync_files();
	}
	bmmac_do_captures();
	if (request_power >= 0)
		handle_requests();
}

/* ---- The frame --------------------------------------------------------------- */

static int speed_percent = 100;
static double frame_due;

/* The lines of the frame buffer changed since the last frame was shown
   (bmmac_screen_lines()): only they are drawn again on the display. */
static int dirty_first = 1 << 30, dirty_last = -1;

void bmmac_screen_lines(int first, int last)
{
	if (first < dirty_first)
		dirty_first = first;
	if (last > dirty_last)
		dirty_last = last;
}

int bmmac_frame_due(void)
{
	/* Paced by the clock (no vsync lock): the emulator paces itself. */
	if (!vsync_lock)
		return -1;
	return host_video_frame_due();
}
static double last_second;
static long frames, frames_at_second;

unsigned long bmmac_frame_count(void)
{
	return frames;
}

int bmmac_speed_percent(void)
{
	return speed_percent;
}

static void show_network_address(void)
{
	static int shown;
	char address[32];
	if (shown || !bmmac_setting_on("webui", TRUE))
		return;
	if (host_network_address(address, sizeof(address))) {
		char text[64];
		snprintf(text, sizeof(text), "Web UI: http://%s/", address);
		osd_notify(text);
		shown = TRUE;
	}
}

void bmmac_frame(void)
{
	double now;

	if (!osd_view) {
		/* What's drawn over the Mac's screen (a notification, the disk
		   light) is drawn again over a fresh copy of it each frame. */
		static int overlay_drawn;
		int w, h;
		double aspect;
		emu_screen_copy(fb_pixels, fb_pitch_px, overlay_drawn);
		emu_screen_view(&w, &h, &aspect);
		overlay_drawn = osd_draw_notification(fb_pixels, fb_pitch_px, w, h);
		overlay_drawn |= draw_disk_light(w, h);
		if (overlay_drawn)
			bmmac_screen_lines(0, BMMAC_FB_H - 1);
	} else {
		bmmac_screen_lines(0, BMMAC_FB_H - 1);
	}
	host_video_present_lines(vsync_lock, dirty_first, dirty_last);
	dirty_first = 1 << 30;
	dirty_last = -1;
	if (!vsync_lock) {
		/* Paced by the clock instead. */
		double period = 1.0 / emu_frame_rate();
		now = host_time();
		if (frame_due == 0.0 || now - frame_due > 0.25)
			frame_due = now;
		frame_due += period;
		if (frame_due > now)
			host_sleep_us((unsigned) ((frame_due - now) * 1000000.0));
	}
	frames++;

	keyboard();
	mouse_and_pads();
	bmmac_do_captures();
	if (menu_requested) {
		menu_requested = FALSE;
		shift_keys = 0;
		emu_release_keys();
		bmmac_menu();
		apply_view();
		emu_screen_copy(fb_pixels, fb_pitch_px, TRUE);
		frame_due = 0.0;
		last_second = host_time();
		frames_at_second = frames;
	}

	now = host_time();
	if (now - last_second >= 1.0) {
		speed_percent = (int) ((frames - frames_at_second) / (now - last_second)
		                       / emu_frame_rate() * 100.0 + 0.5);
		last_second = now;
		frames_at_second = frames;
		emu_sync_disks();
		sync_files();
		show_network_address();
		sound_report();
		disk_report();
	}
	handle_requests();
}

void bmmac_stopped(const char *why)
{
	char text[400];
	snprintf(text, sizeof text, "%s\n\nF12: the menu.", why);
	for (;;) {
		int usage, pressed, key = -1;
		osd_open();
		osd_message(text, FALSE);
		while (key < 0) {
			bmmac_idle();
			host_video_present(TRUE);
			if (request_coldstart || request_autostart) {
				handle_requests();
				osd_close();
				return;
			}
			while (host_key_event(&usage, &pressed))
				if (pressed)
					key = usage;
		}
		if (key == USAGE_POWER) {
			bmmac_request_power(1);
			bmmac_idle();
		}
		if (key != KEY_MENU) {
			osd_close();
			return;
		}
		/* The menu, and then try again. */
		bmmac_menu();
		osd_close();
		return;
	}
}

/* ---- Starting ---------------------------------------------------------------- */

void bmmac_main(void)
{
	int pitch;
	if (host_video_init(BMMAC_FB_W, BMMAC_FB_H, &fb_pixels, &pitch) != 0) {
		printf("BMMacintosh: no display\n");
		for (;;)
			host_sleep_us(1000000);
	}
	fb_pitch_px = pitch / 2;
	clear_framebuffer();
	apply_view();
	/* The log is on the card before each step, in case one of them stops
	   the machine. */
	printf("BMMacintosh: setting the display's rate\n");
	host_log_flush();
	host_display_match_rate(emu_frame_rate());
	host_log_flush();
	measure_refresh_rate();
	update_sync_mode();
	bmmac_sound_rate();
	bmmac_rom_scan();
	printf("BMMacintosh: starting the Mac\n");
	host_log_flush();
	last_second = host_time();
	emu_main();
}
