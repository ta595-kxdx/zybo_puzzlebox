#include <string.h>
#include "oled.h"
#include "spi_pl.h"
#include "ssd.h"
#include "pb_hw.h"

/* AXI GPIO bits -> Pmod OLEDrgb control pins (all ACTIVE HIGH except RES) */
#define OLED_DC     (1u << 0)   /* pin 7  : 0 = command, 1 = data          */
#define OLED_RES    (1u << 1)   /* pin 8  : active low reset               */
#define OLED_VCCEN  (1u << 2)   /* pin 9  : enables the 13 V panel supply  */
#define OLED_PMODEN (1u << 3)   /* pin 10 : enables power to the module    */

#define W 96
#define H 64
#define ROWS 8
#define COLS 16

static spi_t spi;
static u32 ioval;
static u8 rowbuf[W * 8 * 2];                 /* one text row, RGB565 big-endian */
static char  cache_txt[ROWS][COLS + 1];
static u16   cache_col[ROWS];
static int   last_bar = -1;
static u16   last_bar_col;

typedef struct { char c; u8 col[5]; } glyph_t;
static const glyph_t font[] = {
 {' ',{0x00,0x00,0x00,0x00,0x00}},{'!',{0x00,0x00,0x5F,0x00,0x00}},
 {'-',{0x08,0x08,0x08,0x08,0x08}},{'.',{0x00,0x60,0x60,0x00,0x00}},
 {'/',{0x20,0x10,0x08,0x04,0x02}},{'=',{0x14,0x14,0x14,0x14,0x14}},
 {'0',{0x3E,0x51,0x49,0x45,0x3E}},{'1',{0x00,0x42,0x7F,0x40,0x00}},
 {'2',{0x42,0x61,0x51,0x49,0x46}},{'3',{0x21,0x41,0x45,0x4B,0x31}},
 {'4',{0x18,0x14,0x12,0x7F,0x10}},{'5',{0x27,0x45,0x45,0x45,0x39}},
 {'6',{0x3C,0x4A,0x49,0x49,0x30}},{'7',{0x01,0x71,0x09,0x05,0x03}},
 {'8',{0x36,0x49,0x49,0x49,0x36}},{'9',{0x06,0x49,0x49,0x29,0x1E}},
 {':',{0x00,0x36,0x36,0x00,0x00}},{',',{0x00,0x80,0x60,0x00,0x00}},
 {'<',{0x08,0x14,0x22,0x41,0x00}},{'>',{0x00,0x41,0x22,0x14,0x08}},
 {'?',{0x02,0x01,0x51,0x09,0x06}},
 {'A',{0x7E,0x11,0x11,0x11,0x7E}},{'B',{0x7F,0x49,0x49,0x49,0x36}},
 {'C',{0x3E,0x41,0x41,0x41,0x22}},{'D',{0x7F,0x41,0x41,0x22,0x1C}},
 {'E',{0x7F,0x49,0x49,0x49,0x41}},{'F',{0x7F,0x09,0x09,0x09,0x01}},
 {'G',{0x3E,0x41,0x49,0x49,0x7A}},{'H',{0x7F,0x08,0x08,0x08,0x7F}},
 {'I',{0x00,0x41,0x7F,0x41,0x00}},{'J',{0x20,0x40,0x41,0x3F,0x01}},
 {'K',{0x7F,0x08,0x14,0x22,0x41}},{'L',{0x7F,0x40,0x40,0x40,0x40}},
 {'M',{0x7F,0x02,0x0C,0x02,0x7F}},{'N',{0x7F,0x04,0x08,0x10,0x7F}},
 {'O',{0x3E,0x41,0x41,0x41,0x3E}},{'P',{0x7F,0x09,0x09,0x09,0x06}},
 {'Q',{0x3E,0x41,0x51,0x21,0x5E}},{'R',{0x7F,0x09,0x19,0x29,0x46}},
 {'S',{0x46,0x49,0x49,0x49,0x31}},{'T',{0x01,0x01,0x7F,0x01,0x01}},
 {'U',{0x3F,0x40,0x40,0x40,0x3F}},{'V',{0x1F,0x20,0x40,0x20,0x1F}},
 {'W',{0x3F,0x40,0x38,0x40,0x3F}},{'X',{0x63,0x14,0x08,0x14,0x63}},
 {'Y',{0x07,0x08,0x70,0x08,0x07}},{'Z',{0x61,0x51,0x49,0x45,0x43}},
};

static const u8 *glyph(char c)
{
    unsigned i;
    if (c >= 'a' && c <= 'z') c -= 32;
    for (i = 0; i < sizeof(font) / sizeof(font[0]); i++)
        if (font[i].c == c) return font[i].col;
    return font[0].col;
}

static void io_apply(void) { gpio_write(BASE_OLED_IO, 1, ioval); }

static void send(const u8 *p, u32 n, int is_data)
{
    if (is_data) ioval |= OLED_DC; else ioval &= ~OLED_DC;
    io_apply();
    spi_cs(&spi, 1);
    spi_xfer(&spi, p, NULL, n);
    spi_cs(&spi, 0);
}
static void cmd(const u8 *p, u32 n) { send(p, n, 0); }

void oled_init(void)
{
    gpio_dir(BASE_OLED_IO, 1, 0x0);                    /* all outputs */
    ioval = OLED_RES;                                  /* PMODEN=0, VCCEN=0, RES released */
    io_apply();
    spi_init(&spi, BASE_SPI_OLED, 1, 1);               /* SPI mode 3 (mode 0 also works) */

    ioval |= OLED_PMODEN; io_apply(); pb_delay_ms(20); /* module power on */
    ioval &= ~OLED_RES;   io_apply(); pb_delay_ms(2);  /* hardware reset pulse */
    ioval |=  OLED_RES;   io_apply(); pb_delay_ms(5);
    {   /* SSD1331 power-up sequence (same values Digilent's driver uses) */
        const u8 c[] = {
            0xFD,0x12,              /* unlock commands            */
            0xAE,                   /* display off                */
            0xA0,0x72,              /* remap + RGB565 (65k) mode  */
            0xA1,0x00, 0xA2,0x00,   /* start line, display offset */
            0xA4,                   /* normal display             */
            0xA8,0x3F,              /* multiplex ratio 64         */
            0xAD,0x8E,              /* master configuration       */
            0xB0,0x0B, 0xB1,0x31, 0xB3,0xF0,
            0x8A,0x64, 0x8B,0x78, 0x8C,0x64,   /* pre-charge A,B,C */
            0xBB,0x3A, 0xBE,0x3E, 0x87,0x06,
            0x81,0x91, 0x82,0x50, 0x83,0x7D,   /* contrast A,B,C   */
            0x26,0x01               /* enable fill for rectangle draw */
        };
        cmd(c, sizeof c);
    }
    ioval |= OLED_VCCEN; io_apply(); pb_delay_ms(30);  /* panel supply on */
    { const u8 c[] = { 0xAF }; cmd(c, sizeof c); }     /* display on */
    pb_delay_ms(100);
    oled_clear();
    /* If the picture is mirrored/flipped, change the 0xA0 argument (0x72):
     * 0x60 = no remap, 0x62 = mirror X, 0x70/0x72 = flip Y variants. */
}

void oled_clear(void)
{
    const u8 c[] = { 0x25, 0, 0, W - 1, H - 1 };       /* clear window */
    cmd(c, sizeof c);
    pb_delay_ms(2);
    memset(cache_txt, 0, sizeof cache_txt);
    memset(cache_col, 0, sizeof cache_col);
    last_bar = -1;
}

void oled_line(int row, u16 colour, const char *s)
{
    char txt[COLS + 1];
    int i, x, y;
    if (row < 0 || row >= ROWS) return;

    for (i = 0; i < COLS; i++) txt[i] = *s ? *s++ : ' ';
    txt[COLS] = 0;
    if (colour == cache_col[row] && strcmp(txt, cache_txt[row]) == 0) return;
    strcpy(cache_txt[row], txt);
    cache_col[row] = colour;

    for (y = 0; y < 8; y++)
        for (i = 0; i < COLS; i++) {
            const u8 *g = glyph(txt[i]);
            for (x = 0; x < 6; x++) {
                int on = (x < 5) && (y < 7) && ((g[x] >> y) & 1);
                u16 p = on ? colour : OLED_BLACK;
                u8 *d = &rowbuf[(y * W + i * 6 + x) * 2];
                d[0] = (u8)(p >> 8);
                d[1] = (u8)(p & 0xFF);
            }
        }
    {
        const u8 c[] = { 0x15, 0, W - 1, 0x75, (u8)(row * 8), (u8)(row * 8 + 7) };
        cmd(c, sizeof c);
    }
    send(rowbuf, sizeof rowbuf, 1);
    ssd_refresh();                       /* keep the 7-segment display lit */
}

static void rect(int x0, int y0, int x1, int y1, u16 col)
{
    u8 r = (u8)(((col >> 11) & 0x1F) << 1), g = (u8)((col >> 5) & 0x3F), b = (u8)((col & 0x1F) << 1);
    const u8 c[] = { 0x22, (u8)x0, (u8)y0, (u8)x1, (u8)y1, r, g, b, r, g, b };
    cmd(c, sizeof c);
    pb_delay_us(200);                    /* let the draw engine finish */
}

void oled_bar(int w, u16 colour)
{
    if (w < 0) w = 0;
    if (w > W) w = W;
    if (w == last_bar && colour == last_bar_col) return;
    if (w > 0) rect(0, 58, w - 1, 63, colour);
    if (w < W) rect(w, 58, W - 1, 63, OLED_BLACK);
    last_bar = w; last_bar_col = colour;
}
