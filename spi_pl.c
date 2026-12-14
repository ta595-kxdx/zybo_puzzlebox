#include "spi_pl.h"
#include "pb_hw.h"

/* AXI Quad SPI registers (PG153) */
#define SRR     0x40
#define SPICR   0x60
#define SPISR   0x64
#define SPIDTR  0x68
#define SPIDRR  0x6C
#define SPISSR  0x70
/* SPICR bits */
#define CR_SPE     (1u << 1)
#define CR_MASTER  (1u << 2)
#define CR_CPOL    (1u << 3)
#define CR_CPHA    (1u << 4)
#define CR_TXRST   (1u << 5)
#define CR_RXRST   (1u << 6)
#define CR_MANSS   (1u << 7)
#define CR_INHIBIT (1u << 8)
/* SPISR bits */
#define SR_RX_EMPTY (1u << 0)

#define FIFO_DEPTH 16

void spi_init(spi_t *s, UINTPTR base, int cpol, int cpha)
{
    s->base = base;
    Xil_Out32(base + SRR, 0x0A);                       /* soft reset */
    pb_delay_us(10);
    s->cr = CR_SPE | CR_MASTER | CR_MANSS | (cpol ? CR_CPOL : 0) | (cpha ? CR_CPHA : 0);
    Xil_Out32(base + SPICR, s->cr | CR_INHIBIT | CR_TXRST | CR_RXRST);
    Xil_Out32(base + SPISSR, 0xFFFFFFFF);              /* nothing selected */
}

void spi_cs(spi_t *s, int assert)
{
    Xil_Out32(s->base + SPISSR, assert ? 0xFFFFFFFEu : 0xFFFFFFFFu);   /* active low */
}

void spi_xfer(spi_t *s, const u8 *tx, u8 *rx, u32 n)
{
    while (n) {
        u32 chunk = n > FIFO_DEPTH ? FIFO_DEPTH : n, i;

        Xil_Out32(s->base + SPICR, s->cr | CR_INHIBIT);               /* hold while filling */
        for (i = 0; i < chunk; i++)
            Xil_Out32(s->base + SPIDTR, tx ? tx[i] : 0xFF);
        Xil_Out32(s->base + SPICR, s->cr);                            /* go */

        for (i = 0; i < chunk; i++) {                                 /* one RX byte per TX byte */
            u32 guard = 2000000;
            while ((Xil_In32(s->base + SPISR) & SR_RX_EMPTY) && --guard) { }
            { u8 b = (u8)Xil_In32(s->base + SPIDRR); if (rx) rx[i] = b; }
        }
        if (tx) tx += chunk;
        if (rx) rx += chunk;
        n -= chunk;
    }
}
