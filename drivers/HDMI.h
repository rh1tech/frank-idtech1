/*
 * The picture: frank-sdk's frank/video.h (HDMI, VGA or composite, the build's
 * FRANK_VIDEO_OUT) behind the API the firmware uses (drivers/video_hdmi.c).
 * 640x480@60 (composite: PAL or NTSC) from a 320x240 8-bit framebuffer, the
 * output's interrupt on core 1.
 */
#pragma once
#ifndef HDMI_H_
#define HDMI_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum g_out {
    g_out_VGA, g_out_HDMI
} g_out;

// after the final sys clock (a multiple of 126 MHz): starts the output, its
// interrupt on core 1
void graphics_init(g_out g_out);
void graphics_set_tv_pal(bool pal);              // composite: PAL, else NTSC; before init
void graphics_set_res(int w, int h);             // 320x240 only
void graphics_set_buffer(uint8_t *buffer);       // shown at once
void graphics_set_shift(int x, int y);           // picture shift, pixels

// Frame-synchronised updates, applied together at the next vertical blank:
// stage palette entries, commit them, then request the buffer to show.
void graphics_stage_palette(uint8_t i, uint32_t color888);
void graphics_commit_palette(void);              // shown with the next requested buffer
void graphics_request_buffer(uint8_t *buffer);   // show this buffer from the next frame
bool graphics_buffer_pending(void);              // a requested flip has not happened yet
uint32_t graphics_frame_count(void);
bool graphics_wait_vsync(void);                  // false on timeout (no scanout)

// The menus' 640x480: their screen is the game block (src/idt_mem.h), shown
// from the next vertical blank through a black palette (they fade in
// themselves); off: the game's buffers again, its palette for the caller to
// load. false: this output has no 640x480.
bool graphics_set_ui(bool on);
bool graphics_ui(void);
void graphics_set_ui_palette(const uint8_t *rgb);   // 256 RGB triplets
// The CRT look on the game (frank-sdk FRANK_CRT_*; strength 0..10). false:
// not on this output (only HSTX HDMI has it)
bool graphics_set_crt(int mode, int strength);
bool graphics_crt_available(void);

#endif
