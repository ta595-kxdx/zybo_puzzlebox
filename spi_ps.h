/* spi_ps.h - tiny polled master driver for the Zynq PS SPI1 controller (MIO 10..15 = Pmod JF).
 * SS0 = MIO13 (JF1), MOSI = MIO10 (JF2), MISO = MIO11 (JF3), SCLK = MIO12 (JF4). */
#ifndef SPI_PS_H
#define SPI_PS_H
#include "xil_types.h"
void spi_ps_init(int cpol, int cpha);
void spi_ps_xfer(const u8 *tx, u8 *rx, u32 n);   /* one CS frame, n <= 64; tx or rx may be NULL */
#endif
