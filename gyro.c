#include <stddef.h>
#include <stdint.h>
#include "gyro.h"
#include "spi_ps.h"
#include "pb_hw.h"

#define REG_WHO_AM_I  0x0F          /* reads 0xD3 */
#define REG_CTRL1     0x20
#define REG_CTRL4     0x23
#define REG_STATUS    0x27          /* bit 3 = ZYXDA */
#define REG_OUT_X_L   0x28
#define SPI_READ      0x80
#define SPI_MULTI     0x40          /* auto-increment address */

static s32 bias[3];

static u8 rd(u8 reg)
{
    u8 tx[2] = { (u8)(SPI_READ | reg), 0 }, rx[2];
    spi_ps_xfer(tx, rx, 2);
    return rx[1];
}
static void wr(u8 reg, u8 val)
{
    u8 tx[2] = { (u8)(reg & 0x3F), val };
    spi_ps_xfer(tx, NULL, 2);
}
static void read_raw(s32 v[3])
{
    u8 tx[7] = { (u8)(SPI_READ | SPI_MULTI | REG_OUT_X_L) }, rx[7];
    spi_ps_xfer(tx, rx, 7);
    v[0] = (s16)((rx[2] << 8) | rx[1]);
    v[1] = (s16)((rx[4] << 8) | rx[3]);
    v[2] = (s16)((rx[6] << 8) | rx[5]);
}

int gyro_init(void)
{
    spi_ps_init(1, 1);                                 /* PS SPI1 on JF, SPI mode 3 */
    pb_delay_ms(20);
    if (rd(REG_WHO_AM_I) != 0xD3) return -1;
    wr(REG_CTRL1, 0x0F);                               /* 100 Hz, normal mode, X/Y/Z enabled */
    wr(REG_CTRL4, 0x90);                               /* block-data-update, 500 dps full scale */
    pb_delay_ms(300);                                  /* turn-on time */
    return 0;
}

int gyro_data_ready(void) { return (rd(REG_STATUS) & 0x08) != 0; }

void gyro_calibrate(int samples)
{
    int64_t sum[3] = {0, 0, 0};
    int n = 0, i;
    u32 guard = 0;
    while (n < samples && guard++ < 200000) {
        s32 v[3];
        if (!gyro_data_ready()) continue;
        read_raw(v);
        for (i = 0; i < 3; i++) sum[i] += v[i];
        n++;
    }
    if (n) for (i = 0; i < 3; i++) bias[i] = (s32)(sum[i] / n);
}

void gyro_read(gyro_t *g)
{
    s32 v[3];
    read_raw(v);
    g->x = v[0] - bias[0];
    g->y = v[1] - bias[1];
    g->z = v[2] - bias[2];
}

s32 gyro_z_mdps(s32 raw) { return raw * 175 / 10; }    /* 17.5 mdps per count at 500 dps */
