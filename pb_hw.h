/* pb_hw.h - hardware map + tiny helpers (AXI GPIO access, timing) for the Puzzlebox.
 * Base addresses come from xparameters.h, generated from the XSA. The XPAR_ names below
 * follow the cell names used in create_bd.tcl; if you rename a cell in Vivado, rename it here. */
#ifndef PB_HW_H
#define PB_HW_H
#include "xparameters.h"
#include "xil_io.h"
#include "xil_types.h"
#include "xtime_l.h"

#define BASE_BTNSW     XPAR_AXI_GPIO_0_BASEADDR         /* ch1 = BTN3..0 (in), ch2 = SW3..0 (in) */
#define BASE_LEDS      XPAR_AXI_GPIO_1_BASEADDR         /* ch1 = LD3..0 (out)                      */
#define BASE_KYPD      XPAR_AXI_GPIO_KYPD_BASEADDR      /* ch1 = columns (out), ch2 = rows (in)    */
#define BASE_SSD       XPAR_AXI_GPIO_SSD_BASEADDR       /* ch1 = segments A-G + digit select (out) */
#define BASE_OLED_IO   XPAR_AXI_GPIO_OLED_BASEADDR      /* ch1 = D/C, RES, VCCEN, PMODEN (out)     */
#define BASE_SPI_OLED  XPAR_AXI_QUAD_SPI_OLED_BASEADDR
#define BASE_SPI_JSTK  XPAR_AXI_QUAD_SPI_JSTK_BASEADDR
#define BASE_PS_SPI1   0xE0007000UL                      /* Zynq PS SPI1 (fixed address) -> JF Pmod, GYRO */

/* ---- AXI GPIO: DATA 0x0, TRI 0x4, DATA2 0x8, TRI2 0xC  (TRI bit 1 = input) ---- */
static inline void gpio_dir  (UINTPTR b, int ch, u32 tri) { Xil_Out32(b + (ch == 1 ? 0x4 : 0xC), tri); }
static inline void gpio_write(UINTPTR b, int ch, u32 v)   { Xil_Out32(b + (ch == 1 ? 0x0 : 0x8), v); }
static inline u32  gpio_read (UINTPTR b, int ch)          { return Xil_In32(b + (ch == 1 ? 0x0 : 0x8)); }

/* ---- time: Cortex-A9 global timer (free running, no interrupts needed) ---- */
static inline u64 pb_now_us(void)
{ XTime t; XTime_GetTime(&t); return (u64)(t / (COUNTS_PER_SECOND / 1000000UL)); }
static inline u32 pb_now_ms(void)
{ XTime t; XTime_GetTime(&t); return (u32)(t / (COUNTS_PER_SECOND / 1000UL)); }
static inline void pb_delay_us(u32 us)
{ u64 e = pb_now_us() + us; while (pb_now_us() < e) { } }
static inline void pb_delay_ms(u32 ms) { pb_delay_us(ms * 1000u); }
#endif
