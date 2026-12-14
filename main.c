/* main.c - Zybo Puzzlebox: top-level FSM and game loop (runs on the PS, bare metal)
 *
 *  TITLE -> S1 KEYPAD -> S2 SWITCHES -> S3 JOYSTICK -> S4 GYRO -> WIN
 *                 any state: time reaches 0 -> LOSE ; BTN3 -> back to TITLE
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "xil_printf.h"
#include "pb_hw.h"
#include "oled.h"
#include "kypd.h"
#include "ssd.h"
#include "jstk2.h"
#include "gyro.h"

/* ------------------- game configuration (edit to retune the puzzle) ---------- */
#define TIME_LIMIT_S      99
#define PENALTY_S         5
static const char   KEY_CODE[4]  = { '2', '4', 'A', '7' };
static const u8     SW_TARGET    = 0x6;                        /* SW2,SW1 up */
static const jdir_t JOY_SEQ[4]   = { DIR_LEFT, DIR_UP, DIR_RIGHT, DIR_DOWN };
#define GYRO_TARGET_MDEG  90000
#define GYRO_TOL_MDEG     10000
#define GYRO_HOLD_MS      1000

/* ------------------- state ---------------------------------------------------- */
typedef enum { ST_TITLE, ST_KEYPAD, ST_SWITCH, ST_JOY, ST_GYRO, ST_WIN, ST_LOSE } state_t;

static state_t st;
static int     stages_done;
static u32     t_start_ms, t_state_ms, penalty_s, msg_until_ms;
static int     running;
static char    msg[22];
static char    entry[5];
static int     entry_len, joy_idx;
static jdir_t  joy_last;
static int64_t     angle_mdeg;
static u64     gyro_last_us;
static u32     hold_start_ms;
static int     gyro_ok;
static u32     btn_prev;
static u32     last_joy_ms, last_draw_ms;
static int     remaining_s;

static void show_msg(const char *m)
{ snprintf(msg, sizeof msg, "%.16s", m); msg_until_ms = pb_now_ms() + 1200; }

static void penalty(const char *m)
{ penalty_s += PENALTY_S; show_msg(m); }

static void jstk_led(u8 r, u8 g, u8 b) { jstk2_t j; jstk2_read(&j, r, g, b); }

static void enter_state(state_t s)
{
    st = s; t_state_ms = pb_now_ms();
    switch (s) {
    case ST_TITLE:
        running = 0; stages_done = 0; penalty_s = 0; msg[0] = 0;
        remaining_s = TIME_LIMIT_S; jstk_led(0, 0, 40);
        break;
    case ST_KEYPAD:
        if (!running) { running = 1; t_start_ms = pb_now_ms(); }
        entry_len = 0; entry[0] = 0; jstk_led(0, 30, 0);
        break;
    case ST_SWITCH: break;
    case ST_JOY:    joy_idx = 0; joy_last = DIR_NONE; break;
    case ST_GYRO:
        angle_mdeg = 0; hold_start_ms = 0; gyro_last_us = pb_now_us();
        break;
    case ST_WIN:  running = 0; jstk_led(0, 80, 0); break;
    case ST_LOSE: running = 0; jstk_led(80, 0, 0); break;
    }
}

static void next_stage(void)
{
    stages_done++;
    show_msg("STAGE CLEAR!");
    switch (st) {
    case ST_KEYPAD: enter_state(ST_SWITCH); break;
    case ST_SWITCH: enter_state(ST_JOY);    break;
    case ST_JOY:    enter_state(ST_GYRO);   break;
    default:        enter_state(ST_WIN);    break;
    }
}

/* ------------------- per-state logic ------------------------------------------ */
static void step(u32 btn_edge, u32 sw)
{
    u32 now = pb_now_ms();

    switch (st) {
    case ST_TITLE:
        if (btn_edge & 1) enter_state(ST_KEYPAD);
        break;

    case ST_KEYPAD: {
        char k = kypd_poll();
        if (btn_edge & 2) { entry_len = 0; entry[0] = 0; }
        if (k && entry_len < 4) {
            entry[entry_len++] = k; entry[entry_len] = 0;
            if (entry_len == 4) {
                if (memcmp(entry, KEY_CODE, 4) == 0) next_stage();
                else { penalty("WRONG CODE -5S"); entry_len = 0; entry[0] = 0; }
            }
        }
        break; }

    case ST_SWITCH:
        if (btn_edge & 1) {
            if ((sw & 0xF) == SW_TARGET) next_stage();
            else penalty("WRONG SWITCHES -5S");
        }
        break;

    case ST_JOY:
        if (now - last_joy_ms >= 20) {                 /* poll stick at 50 Hz */
            jstk2_t j; jdir_t d;
            last_joy_ms = now;
            jstk2_read(&j, 0, 30, 0);
            d = jstk2_dir(&j);
            if (d != DIR_NONE && joy_last == DIR_NONE) {
                if (d == JOY_SEQ[joy_idx]) { if (++joy_idx == 4) next_stage(); }
                else { joy_idx = 0; penalty("WRONG MOVE -5S"); }
            }
            joy_last = d;
        }
        break;

    case ST_GYRO:
        if (!gyro_ok) {                                 /* debug bypass */
            if (btn_edge & 4) next_stage();
            break;
        }
        if (gyro_data_ready()) {
            gyro_t g; u64 t = pb_now_us();
            gyro_read(&g);
            angle_mdeg += (int64_t)gyro_z_mdps(g.z) * (int64_t)(t - gyro_last_us) / 1000000;
            gyro_last_us = t;
        }
        if (llabs(angle_mdeg - GYRO_TARGET_MDEG) <= GYRO_TOL_MDEG) {
            if (!hold_start_ms) hold_start_ms = now;
            else if (now - hold_start_ms >= GYRO_HOLD_MS) next_stage();
        } else hold_start_ms = 0;
        break;

    case ST_WIN: case ST_LOSE:
        break;
    }
}

/* ------------------- outputs ---------------------------------------------------- */
static char dir_char(jdir_t d)
{ return d == DIR_LEFT ? 'L' : d == DIR_RIGHT ? 'R' : d == DIR_UP ? 'U' : 'D'; }

static void pad16(char *s)               /* pad with spaces to 16 chars */
{ size_t n = strlen(s); while (n < 16) s[n++] = ' '; s[16] = 0; }

static void draw(void)
{
    char l[4][24];
    int i;
    u32 sw = gpio_read(BASE_BTNSW, 2) & 0xF;
    memset(l, 0, sizeof l);

    switch (st) {
    case ST_TITLE:
        snprintf(l[0], 24, "ZYBO PUZZLEBOX");
        snprintf(l[1], 24, "4 STAGES %d SEC", TIME_LIMIT_S);
        snprintf(l[2], 24, "GYRO %s", gyro_ok ? "OK" : "ERROR");
        snprintf(l[3], 24, "BTN0 = START");
        break;
    case ST_KEYPAD:
        snprintf(l[0], 24, "1/4 KEYPAD");
        snprintf(l[1], 24, "TYPE %c %c %c %c", KEY_CODE[0], KEY_CODE[1], KEY_CODE[2], KEY_CODE[3]);
        snprintf(l[2], 24, "ENTRY: %s", entry);
        snprintf(l[3], 24, "BTN1 = CLEAR");
        break;
    case ST_SWITCH:
        snprintf(l[0], 24, "2/4 SWITCHES");
        snprintf(l[1], 24, "SET SW3-0=%c%c%c%c", (SW_TARGET&8)?'1':'0', (SW_TARGET&4)?'1':'0',
                 (SW_TARGET&2)?'1':'0', (SW_TARGET&1)?'1':'0');
        snprintf(l[2], 24, "NOW: %c%c%c%c", (sw&8)?'1':'0', (sw&4)?'1':'0', (sw&2)?'1':'0', (sw&1)?'1':'0');
        snprintf(l[3], 24, "BTN0 = LOCK IN");
        break;
    case ST_JOY:
        snprintf(l[0], 24, "3/4 JOYSTICK");
        snprintf(l[1], 24, "MOVE: %c %c %c %c", dir_char(JOY_SEQ[0]), dir_char(JOY_SEQ[1]),
                 dir_char(JOY_SEQ[2]), dir_char(JOY_SEQ[3]));
        snprintf(l[2], 24, "DONE %d/4", joy_idx);
        snprintf(l[3], 24, "BACK TO CENTER");
        break;
    case ST_GYRO:
        snprintf(l[0], 24, "4/4 GYRO");
        snprintf(l[1], 24, "TURN BOX 90 DEG");
        snprintf(l[2], 24, "ANGLE %ld DEG", (long)(angle_mdeg / 1000));
        snprintf(l[3], 24, gyro_ok ? "HOLD STEADY 1S" : "BTN2 = SKIP");
        break;
    case ST_WIN:
        snprintf(l[0], 24, "UNLOCKED!");
        snprintf(l[1], 24, "TIME LEFT %d S", remaining_s);
        snprintf(l[2], 24, "PENALTY %lu S", (unsigned long)penalty_s);
        snprintf(l[3], 24, "BTN3 = AGAIN");
        break;
    case ST_LOSE:
        snprintf(l[0], 24, "TIME UP!");
        snprintf(l[1], 24, "STAGES DONE %d/4", stages_done);
        snprintf(l[3], 24, "BTN3 = RETRY");
        break;
    }
    for (i = 0; i < 4; i++) pad16(l[i]);
    if (running && st != ST_TITLE) {                    /* timer in the top-right corner */
        char t[8]; snprintf(t, sizeof t, "T%02d", remaining_s); memcpy(&l[0][13], t, 3);
    }

    {   /* colours per state */
        u16 c0 = (st == ST_WIN) ? OLED_GREEN : (st == ST_LOSE) ? OLED_RED : OLED_CYAN;
        oled_line(0, c0,          l[0]);
        oled_line(2, OLED_YELLOW, l[1]);
        oled_line(3, OLED_WHITE,  l[2]);
        oled_line(4, OLED_ORANGE, l[3]);
    }
    {   /* feedback message on row 6 */
        int active = msg[0] && pb_now_ms() < msg_until_ms && st != ST_WIN && st != ST_LOSE;
        u16 c = (strncmp(msg, "WRONG", 5) == 0) ? OLED_RED : OLED_GREEN;
        oled_line(6, c, active ? msg : "");
    }
    {   /* time bar */
        int w = remaining_s * 96 / TIME_LIMIT_S;
        u16 c = remaining_s > 30 ? OLED_GREEN : remaining_s > 10 ? OLED_YELLOW : OLED_RED;
        oled_bar(w, c);
    }
}

static void update_leds(void)
{
    u32 now = pb_now_ms(), v;
    if (st == ST_WIN)       v = ((now / 125) & 1) ? 0xF : 0x0;
    else if (st == ST_LOSE) v = ((now / 250) & 1) ? 0x5 : 0xA;
    else                    v = (1u << stages_done) - 1;
    gpio_write(BASE_LEDS, 1, v);
}

/* ------------------- main ---------------------------------------------------------- */
int main(void)
{
    xil_printf("\r\n== Zybo Puzzlebox ==\r\n");

    gpio_dir(BASE_BTNSW, 1, 0xF);
    gpio_dir(BASE_BTNSW, 2, 0xF);
    gpio_dir(BASE_LEDS,  1, 0x0);
    ssd_init(); kypd_init(); oled_init(); jstk2_init();

    gyro_ok = (gyro_init() == 0);
    if (gyro_ok) { xil_printf("Gyro found, calibrating (keep still)...\r\n"); gyro_calibrate(64); }
    else         xil_printf("Gyro NOT found (WHO_AM_I mismatch). Check JD wiring / SPI mode.\r\n");

    enter_state(ST_TITLE);

    for (;;) {
        u32 now = pb_now_ms();
        u32 btn = gpio_read(BASE_BTNSW, 1) & 0xF;
        u32 sw  = gpio_read(BASE_BTNSW, 2) & 0xF;
        u32 edge = btn & ~btn_prev;
        btn_prev = btn;

        ssd_refresh();                                   /* must run every few ms */

        if (running) {
            int el = (int)((now - t_start_ms) / 1000) + (int)penalty_s;
            remaining_s = TIME_LIMIT_S - el;
            if (remaining_s <= 0) { remaining_s = 0; enter_state(ST_LOSE); }
        }
        ssd_set((u8)remaining_s);

        if (edge & 8) enter_state(ST_TITLE);             /* BTN3 = global reset */
        else          step(edge, sw);

        update_leds();

        if (now - last_draw_ms >= 100) {                 /* OLED at 10 Hz */
            last_draw_ms = now;
            draw();
        }
    }
    return 0;
}
