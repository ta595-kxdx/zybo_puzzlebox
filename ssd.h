/* ssd.h - Pmod SSD (two multiplexed 7-segment digits, one 8-bit GPIO) */
#ifndef SSD_H
#define SSD_H
#include "xil_types.h"
void ssd_init(void);
void ssd_set(u8 value_0_99);
void ssd_refresh(void);     /* call often (every loop); flips digit every ~2 ms */
#endif
