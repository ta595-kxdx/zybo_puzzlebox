/* gyro.h - Pmod GYRO (ST L3G4200D, 3-axis, SPI mode 3) */
#ifndef GYRO_H
#define GYRO_H
#include "xil_types.h"
typedef struct { s32 x, y, z; } gyro_t;                 /* raw counts, bias already subtracted */

int  gyro_init(void);                                   /* 0 = OK, -1 = WHO_AM_I mismatch */
void gyro_calibrate(int samples);                       /* keep the board still */
int  gyro_data_ready(void);                             /* new X/Y/Z sample available */
void gyro_read(gyro_t *g);
s32  gyro_z_mdps(s32 raw);                              /* counts -> milli-degrees per second */
#endif
