# create_bd.tcl - builds the Puzzlebox block design (UNTESTED starting point:
# if a step errors, finish that step in the GUI using the table in README.md).
# Prereq: open Vivado project for your Zybo part, then:  source create_bd.tcl
set bd_name puzzlebox_bd
create_bd_design $bd_name

# ---------------- Zynq PS ----------------
set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7 processing_system7_0]
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
  -config {make_external "FIXED_IO, DDR" apply_board_preset "1" Master "Disable" Slave "Disable"} $ps
set_property -dict [list CONFIG.PCW_USE_M_AXI_GP0 {1} CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ {100}] $ps
# Pmod GYRO sits on JF = PS MIO Pmod (MIO13 CS, MIO10 MOSI, MIO11 MISO, MIO12 SCLK): use PS SPI1 on MIO 10..15.
# (Property names are from memory: if Vivado rejects them, tick it in the GUI: PS-PL Configuration >
#  Peripheral I/O Pins > SPI 1 > MIO 10 .. 15.)
set_property -dict [list CONFIG.PCW_SPI1_PERIPHERAL_ENABLE {1} CONFIG.PCW_SPI1_SPI1_IO {MIO 10 .. 15}] $ps

# ---------------- helpers ----------------
proc bport {dir name w} {
  if {$w > 1} { create_bd_port -dir $dir -from [expr {$w-1}] -to 0 $name } else { create_bd_port -dir $dir $name }
  return [get_bd_ports $name]
}
proc mk_gpio {name d1 w1 {d2 ""} {w2 0}} {
  set g [create_bd_cell -type ip -vlnv xilinx.com:ip:axi_gpio $name]
  set cfg [list CONFIG.C_GPIO_WIDTH $w1 \
    CONFIG.C_ALL_INPUTS  [expr {$d1 eq "in"}] CONFIG.C_ALL_OUTPUTS [expr {$d1 eq "out"}]]
  if {$d2 ne ""} {
    lappend cfg CONFIG.C_IS_DUAL 1 CONFIG.C_GPIO2_WIDTH $w2 \
      CONFIG.C_ALL_INPUTS_2 [expr {$d2 eq "in"}] CONFIG.C_ALL_OUTPUTS_2 [expr {$d2 eq "out"}]
  }
  set_property -dict $cfg $g
  return $g
}
proc mk_spi {name ratio pfx} {
  set s [create_bd_cell -type ip -vlnv xilinx.com:ip:axi_quad_spi $name]
  set_property -dict [list CONFIG.C_SCK_RATIO $ratio] $s      ;# standard SPI mode, 8-bit, FIFO 16
  connect_bd_net [get_bd_pins processing_system7_0/FCLK_CLK0] [get_bd_pins $name/ext_spi_clk]
  connect_bd_net [bport O ${pfx}_sclk 1] [get_bd_pins $name/sck_o]
  connect_bd_net [bport O ${pfx}_mosi 1] [get_bd_pins $name/io0_o]
  connect_bd_net [create_bd_port -dir O -from 0 -to 0 ${pfx}_cs] [get_bd_pins $name/ss_o]   ;# 1-bit vector -> XDC uses ${pfx}_cs[0]
  return $s
}

# ---------------- on-board GPIO ----------------
mk_gpio axi_gpio_0 in 4 in 4                         ;# buttons (ch1) + switches (ch2)
connect_bd_net [bport I btns_4bits 4] [get_bd_pins axi_gpio_0/gpio_io_i]
connect_bd_net [bport I sws_4bits  4] [get_bd_pins axi_gpio_0/gpio2_io_i]
mk_gpio axi_gpio_1 out 4                             ;# LEDs
connect_bd_net [bport O leds_4bits 4] [get_bd_pins axi_gpio_1/gpio_io_o]

# ---------------- Pmod GPIO blocks ----------------
mk_gpio axi_gpio_kypd out 4 in 4                     ;# columns out, rows in
connect_bd_net [bport O kypd_col 4] [get_bd_pins axi_gpio_kypd/gpio_io_o]
connect_bd_net [bport I kypd_row 4] [get_bd_pins axi_gpio_kypd/gpio2_io_i]
mk_gpio axi_gpio_ssd out 8
connect_bd_net [bport O ssd_out 8]  [get_bd_pins axi_gpio_ssd/gpio_io_o]
mk_gpio axi_gpio_oled out 4                          ;# DC, RES, VCCEN, PMODEN
connect_bd_net [bport O oled_ctl 4] [get_bd_pins axi_gpio_oled/gpio_io_o]

# ---------------- SPI blocks ----------------
mk_spi axi_quad_spi_oled 16  oled                    ;# 6.25 MHz (SSD1331 max ~6.6 MHz), mode 3 set in software
set c0 [create_bd_cell -type ip -vlnv xilinx.com:ip:xlconstant const_gnd]
set_property -dict [list CONFIG.CONST_VAL {0} CONFIG.CONST_WIDTH {1}] $c0
connect_bd_net [get_bd_pins const_gnd/dout] [get_bd_pins axi_quad_spi_oled/io1_i]   ;# OLED has no MISO

mk_spi axi_quad_spi_jstk 128 jstk                    ;# 781 kHz (JSTK2 max 1 MHz)
connect_bd_net [bport I jstk_miso 1] [get_bd_pins axi_quad_spi_jstk/io1_i]


# ---------------- AXI interconnect / reset (connection automation) ----------------
set intc "New AXI Interconnect"
foreach cell {axi_gpio_0 axi_gpio_1 axi_gpio_kypd axi_gpio_ssd axi_gpio_oled
              axi_quad_spi_oled axi_quad_spi_jstk} {
  apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config [list \
    Clk_master Auto Clk_slave Auto Clk_xbar Auto Master /processing_system7_0/M_AXI_GP0 \
    Slave /$cell/S_AXI intc_ip $intc master_apm 0] [get_bd_intf_pins $cell/S_AXI]
  set intc /ps7_0_axi_periph
}

regenerate_bd_layout
validate_bd_design
save_bd_design
puts "Block design done. Next: Create HDL Wrapper, add puzzlebox.xdc, generate bitstream, export XSA."
