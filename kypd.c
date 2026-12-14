#include "kypd.h"
#include "pb_hw.h"

/* Pmod pins 1-4 = COL4..COL1 (gpio col bit 0..3), pins 7-10 = ROW4..ROW1 (gpio row bit 0..3).
 * Silkscreen layout:  1 2 3 A / 4 5 6 B / 7 8 9 C / 0 F E D   (indexed [row][col], ROW1/COL1 = 0).
 * If keys come out mirrored on your module, change the two "3 -" index flips in scan(). */
static const char keymap[4][4] = {
    {'1','2','3','A'}, {'4','5','6','B'}, {'7','8','9','C'}, {'0','F','E','D'}
};
static char last, stable;
static u64  t_change;

void kypd_init(void)
{
    gpio_dir(BASE_KYPD, 1, 0x0);       /* columns: outputs */
    gpio_dir(BASE_KYPD, 2, 0xF);       /* rows: inputs (pull-ups set in the XDC) */
    gpio_write(BASE_KYPD, 1, 0xF);
}

static char scan(void)
{
    int i, j;
    for (i = 0; i < 4; i++) {
        u32 rows;
        gpio_write(BASE_KYPD, 1, 0xF & ~(1u << i));    /* pull one column low */
        pb_delay_us(10);
        rows = gpio_read(BASE_KYPD, 2) & 0xF;
        if (rows != 0xF) {
            for (j = 0; j < 4; j++)
                if (!(rows & (1u << j))) {
                    gpio_write(BASE_KYPD, 1, 0xF);
                    return keymap[3 - j][3 - i];
                }
        }
    }
    gpio_write(BASE_KYPD, 1, 0xF);
    return 0;
}

char kypd_poll(void)
{
    char k = scan();
    u64 now = pb_now_us();
    if (k != last) { last = k; t_change = now; return 0; }
    if (now - t_change < 20000) return 0;              /* must be steady for 20 ms */
    if (k != stable) { stable = k; if (k) return k; }  /* report on press only     */
    return 0;
}
