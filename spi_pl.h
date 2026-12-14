/* spi_pl.h - minimal polled master driver for the AXI Quad SPI IP in Standard-SPI mode
 * (8-bit transfers, FIFOs enabled, depth 16, manual slave-select). */
#ifndef SPI_PL_H
#define SPI_PL_H
#include "xil_types.h"

typedef struct { UINTPTR base; u32 cr; } spi_t;

void spi_init(spi_t *s, UINTPTR base, int cpol, int cpha);
void spi_cs  (spi_t *s, int assert);                           /* 1 = select, 0 = release  */
void spi_xfer(spi_t *s, const u8 *tx, u8 *rx, u32 n);          /* tx or rx may be NULL     */
#endif
