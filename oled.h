/* oled.h - Digilent Pmod OLEDrgb (96x64, 16-bit colour, SSD1331 controller)
 * Text layout: 8 text rows (0..7) x 16 chars, 6x8 pixel cells. Row 7 shares pixels
 * with the time bar (y = 58..63), so the game uses rows 0..6 only. */
#ifndef OLED_H
#define OLED_H
#include "xil_types.h"

/* RGB565 colours */
#define OLED_BLACK  0x0000
#define OLED_WHITE  0xFFFF
#define OLED_RED    0xF800
#define OLED_GREEN  0x07E0
#define OLED_BLUE   0x001F
#define OLED_YELLOW 0xFFE0
#define OLED_CYAN   0x07FF
#define OLED_ORANGE 0xFD20

void oled_init(void);
void oled_clear(void);
void oled_line(int row, u16 colour, const char *s);  /* redraws only if text/colour changed */
void oled_bar(int width_px, u16 colour);             /* horizontal bar, 0..96 px, y=58..63 */
#endif
