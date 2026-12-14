#include "jstk2.h"
#include "spi_pl.h"
#include "pb_hw.h"

#define JSTK_INVERT_X  0       /* set to 1 if LEFT/RIGHT come out swapped */
#define JSTK_INVERT_Y  0       /* set to 1 if UP/DOWN come out swapped    */
#define THRESH         280     /* distance from centre (512) that counts as a deliberate push */

static spi_t spi;

void jstk2_init(void)
{
    jstk2_t j;
    spi_init(&spi, BASE_SPI_JSTK, 0, 0);               /* SPI mode 0 */
    pb_delay_ms(20);
    jstk2_read(&j, 0, 0, 0);
}

void jstk2_read(jstk2_t *j, u8 r, u8 g, u8 b)
{
    const u8 tx[5] = { 0x84, r, g, b, 0x00 };          /* 0x84 = set LED RGB; reply is the 5-byte data packet */
    u8 rx[5];
    int i;
    spi_cs(&spi, 1);
    pb_delay_us(20);
    for (i = 0; i < 5; i++) {                          /* byte-at-a-time: the PIC needs a gap between bytes */
        spi_xfer(&spi, &tx[i], &rx[i], 1);
        pb_delay_us(30);
    }
    spi_cs(&spi, 0);
    pb_delay_us(30);
    j->x   = (u16)(rx[0] | ((rx[1] & 0x03) << 8));
    j->y   = (u16)(rx[2] | ((rx[3] & 0x03) << 8));
    j->btn = rx[4] & 0x03;
}

jdir_t jstk2_dir(const jstk2_t *j)
{
    int dx = (int)j->x - 512, dy = (int)j->y - 512;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (JSTK_INVERT_X) dx = -dx;
    if (JSTK_INVERT_Y) dy = -dy;
    if (ax < THRESH && ay < THRESH) return DIR_NONE;
    if (ax >= ay) return dx > 0 ? DIR_RIGHT : DIR_LEFT;
    return dy > 0 ? DIR_UP : DIR_DOWN;
}
