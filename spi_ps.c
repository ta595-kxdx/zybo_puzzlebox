#include "spi_ps.h"
#include "pb_hw.h"

/* PS SPI registers (UG585 ch.17) */
#define SPI_CR   0x00
#define SPI_SR   0x04
#define SPI_ER   0x14
#define SPI_TXD  0x1C
#define SPI_RXD  0x20
/* CR bits */
#define CR_MSTR      (1u << 0)
#define CR_CPOL      (1u << 1)
#define CR_CPHA      (1u << 2)
#define CR_BAUD(x)   ((u32)(x) << 3)       /* 4 = divide ref clock by 32 -> ~5 MHz at 166 MHz */
#define CR_SS_SHIFT  10                    /* 4-bit one-hot, active low */
#define CR_SSFORCE   (1u << 14)            /* we drive SS by hand, so one call = one CS frame */
/* SR bits */
#define SR_RX_NOT_EMPTY (1u << 4)

static u32 cr_idle;

void spi_ps_init(int cpol, int cpha)
{
    Xil_Out32(BASE_PS_SPI1 + SPI_ER, 0);
    cr_idle = CR_MSTR | (cpol ? CR_CPOL : 0) | (cpha ? CR_CPHA : 0) | CR_BAUD(4)
            | CR_SSFORCE | (0xFu << CR_SS_SHIFT);               /* all SS high */
    Xil_Out32(BASE_PS_SPI1 + SPI_CR, cr_idle);
    while (Xil_In32(BASE_PS_SPI1 + SPI_SR) & SR_RX_NOT_EMPTY)    /* flush RX */
        (void)Xil_In32(BASE_PS_SPI1 + SPI_RXD);
    Xil_Out32(BASE_PS_SPI1 + SPI_ER, 1);
}

void spi_ps_xfer(const u8 *tx, u8 *rx, u32 n)
{
    u32 i;
    u32 cr_sel = (cr_idle & ~(0xFu << CR_SS_SHIFT)) | (0xEu << CR_SS_SHIFT);   /* SS0 low */
    if (n > 64) n = 64;
    Xil_Out32(BASE_PS_SPI1 + SPI_CR, cr_sel);
    for (i = 0; i < n; i++) Xil_Out32(BASE_PS_SPI1 + SPI_TXD, tx ? tx[i] : 0xFF);
    for (i = 0; i < n; i++) {
        u32 guard = 2000000;
        while (!(Xil_In32(BASE_PS_SPI1 + SPI_SR) & SR_RX_NOT_EMPTY) && --guard) { }
        { u8 b = (u8)Xil_In32(BASE_PS_SPI1 + SPI_RXD); if (rx) rx[i] = b; }
    }
    Xil_Out32(BASE_PS_SPI1 + SPI_CR, cr_idle);                    /* SS high */
}
