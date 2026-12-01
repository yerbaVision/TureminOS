// The 2.8" ILI9341 module 240x320 (KMRTM28028-SPI / ARCELI, TN, touch unused), SPI (LovyanGFX), used in landscape.
// Pins: SCK 12, SDI(MOSI) 11, DC 13, CS 10, RESET 14, LED 21. Header so the Arduino auto-prototypes never see the class.
// (The 1.69" ST7789 of the first prototypes was removed on 2026-11-24: only the 2.8" exists.)
#pragma once
#include <LovyanGFX.hpp>

// One status chip on the display (here, not in display.ino: Arduino auto-prototypes)
struct Chip {
  const char *label;
  bool on;
  uint16_t col;
};

class Display : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;

 public:
  Display() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 36000000;  // 40 MHz flickered over breadboard wires, 27 MHz was too slow for smooth motion (2026-10-23)
    b.pin_sclk = 12;
    b.pin_mosi = 11;
    b.pin_miso = -1;
    b.pin_dc = 13;
    b.dma_channel = SPI_DMA_CH_AUTO;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = 10;
    p.pin_rst = 14;
    p.panel_width = 240;
    p.panel_height = 320;
    p.memory_width = 240;
    p.memory_height = 320;
    p.offset_x = 0;
    p.offset_y = 0;
    p.invert = false;  // TN glass
    p.readable = false;
    p.bus_shared = false;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = 21;
    l.pwm_channel = 7;
    l.freq = 25000;  // 12 kHz: slight visible flicker on main board V2.5 at 55 % (P-FET, 2026-11-14)
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};
