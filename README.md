# Zybo Z7 Puzzlebox – block design, software, and build steps

Game flow: TITLE → 1 KEYPAD code → 2 SWITCH pattern → 3 JOYSTICK sequence → 4 GYRO 90° turn → WIN.
99 s timer (SSD + OLED bar), −5 s per mistake, any state → LOSE at 0 s, BTN3 = reset.

Uses the **Pmod OLEDrgb** (96×64, 16-bit colour, SSD1331, 12-pin) rather than the 128×32 OLED in the proposal PDF.
The FSM runs as bare-metal C on the Zynq PS; the PL provides peripheral interfaces.

## 1. Pmod placement (Zybo Z7-20)

| Port | Pins used | Device | Interface |
|---|---|---|---|
| JA | all 12 | Pmod KYPD | AXI GPIO: cols 1-4 out, rows 7-10 in (pull-ups) |
| JB | bottom row (7-10) | Pmod SSD pins 1-4 (AA-AD) | AXI GPIO `ssd_out[3:0]` |
| JC | bottom row (7-10) | Pmod SSD pins 7-10 (AE-AG, C) | AXI GPIO `ssd_out[7:4]` |
| JD | top row (1-4) | Pmod JSTK2 | AXI Quad SPI, mode 0, 0.78 MHz |
| JE | all 12 (pin 3 NC) | Pmod OLEDrgb | AXI Quad SPI, mode 3, 6.25 MHz + GPIO for D/C, RES, VCCEN, PMODEN |
| JF | all 12 | Pmod GYRO | **PS SPI1 on MIO 10..15** (JF is wired to the PS, not the PL) |

SSD wiring: the SSD is one 12-pin module, so use two 6-pin cables/jumpers: SSD top row → JB bottom row,
SSD bottom row → JC bottom row, keeping pin order.

## 2. Block design

Clock `FCLK_CLK0` = 100 MHz. One AXI Interconnect fans `M_AXI_GP0` out to 7 slaves.

| Cell | IP | Config | External ports |
|---|---|---|---|
| processing_system7_0 | ZYNQ7 PS | board preset, M_AXI_GP0, FCLK0 100 MHz, **SPI1 on MIO 10..15** | DDR, FIXED_IO |
| rst_ps7_0_100M | Processor System Reset | default | – |
| axi_gpio_0 | AXI GPIO dual | ch1 4-in, ch2 4-in | `btns_4bits`, `sws_4bits` |
| axi_gpio_1 | AXI GPIO | 4-out | `leds_4bits` |
| axi_gpio_kypd | AXI GPIO dual | ch1 4-out, ch2 4-in | `kypd_col`, `kypd_row` |
| axi_gpio_ssd | AXI GPIO | 8-out | `ssd_out[7:0]` |
| axi_gpio_oled | AXI GPIO | 4-out | `oled_ctl[3:0]` = D/C, RES, VCCEN, PMODEN |
| axi_quad_spi_oled | AXI Quad SPI | Standard, SCK ratio 16, MISO tied low | `oled_sclk`, `oled_mosi`, `oled_cs[0]` |
| axi_quad_spi_jstk | AXI Quad SPI | Standard, SCK ratio 128 | `jstk_sclk`, `jstk_mosi`, `jstk_miso`, `jstk_cs[0]` |

Versus the previous version: the gyro's AXI Quad SPI and its INT GPIO are **gone**, replaced by PS SPI1.

## 3. Vivado

1. New project for xc7z020clg400-1 (Zybo Z7-20) with Digilent's board files installed.
2. Tcl console: `source create_bd.tcl` (untested; if a step fails, finish it by hand from the table above).
   Check the PS: PS-PL Configuration → Peripheral I/O Pins → **SPI 1 ticked, MIO 10 .. 15**.
3. Address Editor: all 7 slaves assigned. Validate Design.
4. Create HDL Wrapper. Add `puzzlebox_zybo_z7.xdc`.
5. Generate Bitstream → File → Export → Export Hardware (include bitstream) → `.xsa`.

## 4. Vitis

1. Platform component from the `.xsa` (standalone, ps7_cortexa9_0), build it.
2. Application component → Empty Application (C). Copy all `.c`/`.h` here into `src`. Build.
3. Check `xparameters.h` has `XPAR_AXI_GPIO_{0,1,KYPD,SSD,OLED}_BASEADDR` and `XPAR_AXI_QUAD_SPI_{OLED,JSTK}_BASEADDR`;
   if you renamed cells, edit `pb_hw.h`.
4. JP5 on JTAG, UART terminal 115200 8N1, Run. The run flow executes `ps7_init`, which is what muxes MIO 10..15 to SPI1.

## 5. Source files

main.c (FSM) · pb_hw.h (addresses, GPIO, timer) · spi_pl.c/h (AXI Quad SPI) · **spi_ps.c/h (PS SPI1 for the gyro)** ·
oled.c/h · ssd.c/h · kypd.c/h · jstk2.c/h · gyro.c/h

## 6. Not verified on hardware

- Pin lines come from your Master XDC, and the C code compiles against stub headers. Nothing was run on a board.
- Tcl property names for PS SPI1 (`PCW_SPI1_*`) are from memory; the GUI fallback is in step 3.
- That SPI1's MIO 10..15 group puts SS0 on MIO13, MOSI on 10, MISO on 11, SCLK on 12 (matching JF1-4) is inferred from
  how JF is wired, so confirm it in the PS configuration pin list.
- `spi_ps.c` is a register-level driver written from the Zynq TRM layout, not the Xilinx `XSpiPs` driver.
  If the gyro reports "NOT found", this is the first place to look.
- SSD digit order, keypad mirroring, joystick axis signs: one-line flips in `ssd.c`, `kypd.c`, `jstk2.c`.
