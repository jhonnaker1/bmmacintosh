//
// layout.h
//
// Where the Mac's picture goes on the display, for every Pi: the
// framebuffer and the direct display driver on the Pi 4 and 5
// (src/av/video.cpp) and the firmware's layer on the others
// (src/kernel.cpp). Kept apart from them so the PC can test it
// (tools/pi4scaler/test_layout.cpp).
//
// The picture fills the display's height (times SCALE, the menu's Screen
// Size), its width following ASPECT, its shape on the screen. Sharp
// pictures are a whole number of display lines for each of the Mac's
// (REPEAT), so the lines are all alike. A picture wider than the display
// (a 4:3 or 3:2 Mac on a 5:4 monitor) is made smaller, never squashed:
// sharp, with fewer repeats; otherwise, as wide as the display and as tall
// as its shape makes it.
//
// This file is part of BMMacintosh, a bare metal 68k Macintosh emulator for
// the Raspberry Pi. See LICENSE for licensing details.
//

#ifndef BMMAC_AV_LAYOUT_H
#define BMMAC_AV_LAYOUT_H

struct PictureLayout {
  unsigned x, y, w, h;  // on the display, centred
  unsigned repeat;      // display lines a Mac line (sharp; 1 otherwise)
};

inline PictureLayout LayOutPicture(unsigned display_w, unsigned display_h,
                                   unsigned view_w, unsigned view_h,
                                   double aspect, double scale, bool sharp) {
  PictureLayout l = {0, 0, 1, 1, 1};
  if (display_w == 0 || display_h == 0 || view_w == 0 || view_h == 0 ||
      aspect <= 0.0) {
    return l;
  }
  if (scale <= 0.1 || scale > 1.0) {
    scale = 1.0;
  }
  unsigned h;
  if (sharp) {
    unsigned repeat = (unsigned)(display_h * scale) / view_h;
    while (repeat > 1 && repeat * view_h * aspect > display_w) {
      repeat--;
    }
    if (repeat == 0) {
      repeat = 1;
    }
    l.repeat = repeat;
    h = repeat * view_h;
  } else {
    h = (unsigned)(display_h * scale);
  }
  if (h > display_h) {
    h = display_h;  // a sharp picture taller than the display: shrunk
  }
  if (h == 0) {
    h = 1;
  }
  unsigned w = (unsigned)(h * aspect + 0.5);
  if (w > display_w) {
    w = display_w;
    h = (unsigned)(w / aspect + 0.5);
    if (h == 0) {
      h = 1;
    }
  }
  l.w = w;
  l.h = h;
  l.x = (display_w - w) / 2;
  l.y = (display_h - h) / 2;
  return l;
}

// Whether a picture without the smooth option is shown with sharp pixels
// (nearest neighbour): yes, unless it is smaller on the display than the
// view (a 1024x768 Mac on a 720p one). Sharp, that would leave out lines and
// columns, and text couldn't be read.
inline bool ShownSharp(unsigned view_w, unsigned view_h, unsigned w, unsigned h) {
  return w >= view_w && h >= view_h;
}

// The view shown until the emulator chooses the Mac's screen in its buffer,
// which holds the largest one (1600x1200 for the Mac II): the buffer's
// corner, no larger than the display. All of it would have to be shrunk
// further than the Pi 4 and 5's display hardware can (to 2/3) on a 720p
// display, and the direct display driver was given up for good.
inline void FirstView(unsigned buffer_w, unsigned buffer_h, unsigned display_w,
                      unsigned display_h, unsigned *w, unsigned *h) {
  *w = display_w != 0 && buffer_w > display_w ? display_w : buffer_w;
  *h = display_h != 0 && buffer_h > display_h ? display_h : buffer_h;
}

// The size the CRT shader draws a VIEW_H line view at, for a picture shown
// DEST_W x DEST_H, drawing no more than MAX_H lines: the size shown, or a
// whole fraction of it the display enlarges sharply (*SHARP). But the
// scanlines need more lines drawn than the view has (at as many, an 800x600
// Mac on a 1200-line display, they vanish): with less than 1.2 drawn to a
// line of the view, it is drawn at MAX_H lines, and enlarged smoothly.
inline void CrtDrawSize(unsigned dest_w, unsigned dest_h, unsigned view_h, unsigned max_h,
                        unsigned *w, unsigned *h, bool *sharp) {
  unsigned divide = (dest_h + max_h - 1) / max_h;
  *w = dest_w / divide;
  *h = dest_h / divide;
  *sharp = true;
  if (divide > 1 && *h * 5 < view_h * 6) {
    *w = dest_w * max_h / dest_h;
    *h = max_h;
    *sharp = false;
  }
}

#endif
