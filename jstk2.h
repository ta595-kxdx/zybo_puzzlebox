/* jstk2.h - Pmod JSTK2 two-axis joystick (SPI mode 0, <= 1 MHz) */
#ifndef JSTK2_H
#define JSTK2_H
#include "xil_types.h"
typedef enum { DIR_NONE = 0, DIR_LEFT, DIR_RIGHT, DIR_UP, DIR_DOWN } jdir_t;
typedef struct { u16 x, y; u8 btn; } jstk2_t;          /* x,y: 0..1023, centre ~512; btn bit0 = stick, bit1 = trigger */

void   jstk2_init(void);
void   jstk2_read(jstk2_t *j, u8 r, u8 g, u8 b);        /* reads position AND sets the on-board RGB LED */
jdir_t jstk2_dir(const jstk2_t *j);                     /* dominant direction past the dead-zone */
#endif
