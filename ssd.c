#include "ssd.h"
#include "pb_hw.h"

/* gpio bits 0..6 = segments A..G (active high), bit 7 = C (digit select) */
#define SSD_TENS_WHEN_C  0     /* level of C that shows the TENS digit. If the two digits */
                               /* appear swapped on your module, change this to 1.        */
static const u8 seg[10] = { 0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F };
static u8 value;
static int digit;
static u64 last_us;

void ssd_init(void)
{
    gpio_dir(BASE_SSD, 1, 0x0);
    gpio_write(BASE_SSD, 1, 0);
    last_us = pb_now_us();
}

void ssd_set(u8 v) { value = v > 99 ? 99 : v; }

void ssd_refresh(void)
{
    u64 now = pb_now_us();
    u8 d, c;
    if (now - last_us < 2000) return;
    last_us = now;
    digit ^= 1;                                        /* 1 = tens, 0 = ones */
    d = digit ? value / 10 : value % 10;
    c = (digit ? SSD_TENS_WHEN_C : !SSD_TENS_WHEN_C) ? 0x80 : 0x00;
    gpio_write(BASE_SSD, 1, seg[d] | c);               /* segments + select in one write: no ghosting */
}
