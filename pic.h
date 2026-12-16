// pic.h - a listing's photo for the phone: a JPEG or PNG file -> the 256 x 256 texture the Item page shows.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define PIC_SIDE 256
#define PIC_BYTES (PIC_SIDE * PIC_SIDE)   // BC7: 16 bytes per 4 x 4 block
// file (n bytes: JPEG, PNG or a GIF's first frame) -> out (PIC_BYTES): the picture whole, centred, the rest dark.
// 0, or -1: not a picture this reads, -2: too big, -3: out of memory.
int pic_decode(const void *file, size_t n, uint8_t *out);
// rgb (w x h, 3 bytes a pixel) -> out (PIC_BYTES); as pic_decode.
int pic_pack(const uint8_t *rgb, int w, int h, uint8_t *out);
// tests: one block back to its 16 RGBA pixels, and where block (bx, by) lies in the texture
void pic_unpack_block(const uint8_t in[16], uint8_t px[16][4]);
int pic_block_at(int bx, int by);
