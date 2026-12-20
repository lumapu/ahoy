//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#if defined(ENABLE_PLUGIN_DISPLAY) &&                                                                                  \
    (defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1306_128X64) ||                                                         \
     defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64) ||                                                          \
     defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64))
    #define DISPLAY_OLED_USED
#endif
