//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de - 128x32 Mono Display with Manual Layout
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include "Display_Mono.h"
#include "../plugin_lang.h"
#include <Wire.h>

class DisplayMono128X32 : public DisplayMono {
    public:
        DisplayMono128X32() : DisplayMono() {
            mExtra = 0;
        }

        void config(SettingDisplay *cfg) override {
            mCfg = cfg;
        }

        void init(DisplayData *displayData) override {
            u8g2_cb_t *rot = (u8g2_cb_t *)(( mCfg->rot != 0x00) ? U8G2_R2 : U8G2_R0);

            #if defined(UTIL_I2C)
                monoInit(new U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C(rot, 0xff), displayData);
            #else /*UTIL_I2C*/
                monoInit(new U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C(rot, 0xff, mCfg->disp_clk, mCfg->disp_data), displayData);
            #endif /*UTIL_I2C*/

            widthShrink = (mCfg->screenSaver == 1) ? pixelShiftRange : 0;

            // No graph for 32px height - too small
            if (mCfg->graph_ratio > 0) {
                mCfg->graph_ratio = 0; // Force disable graph
            }
        }

        // Manual layout for 128x32 displays - very compact
        void setupDisplayLayout() override {
            // Logo/startup screen positions - compact
            mLineYOffsets[l_Website] = 20;   // "ahoydtu.de"
            mLineYOffsets[l_Ahoy] = 10;      // "Ahoy!DTU"
            mLineYOffsets[l_Version] = 30;   // Version string

            // Runtime display positions - only essentials fit
            mLineYOffsets[l_Time] = 8;       // Top line - compact font
            mLineYOffsets[l_Status] = 18;    // Middle - status or IP
            mLineYOffsets[l_TotalPower] = 30; // Bottom - main power value
            mLineYOffsets[l_YieldDay] = 32;   // Off-screen - rotate with total
            mLineYOffsets[l_YieldTotal] = 32; // Off-screen - rotate with daily
            mLineYOffsets[l_RSSI] = 30;      // Same line as power (symbols)
        }

        void disp() override {
            mDisplay->clearBuffer();
            calcPixelShift(pixelShiftRange);

            // Render compact content for 32px height
            drawDateandTime();
            renderStatus();
            renderPowerCompact();
            renderYieldsRotating(); // Rotate between daily/total
            renderSymbolsCompact();

            mDisplay->sendBuffer();
            mExtra++;
        }

        // Display-specific implementations
        uint8_t getLineCount() const override { return l_MAX_LINES; }
        uint8_t getTimeLineIndex() const override { return l_Time; }
        uint8_t getPixelShiftRange() const override { return pixelShiftRange; }

        // Compact font selection for 128x32
        void setLineFont(uint8_t line) override {
            switch(line) {
                case l_Ahoy:
                    mDisplay->setFont(u8g2_font_6x10_tf);
                    break;
                case l_Website:
                    mDisplay->setFont(u8g2_font_5x7_mf);
                    break;
                case l_Version:
                    mDisplay->setFont(u8g2_font_4x6_tf);
                    break;
                case l_TotalPower:
                    mDisplay->setFont(u8g2_font_ncenB10_tr); // Smaller than 128x64
                    break;
                case l_YieldDay:
                case l_YieldTotal:
                    mDisplay->setFont(u8g2_font_6x10_tf);
                    break;
                default:
                    mDisplay->setFont(u8g2_font_6x10_tf); // Compact default
            }
        }

    private:
        const uint8_t pixelShiftRange = 7; // Smaller range for compact display
        uint8_t widthShrink = 0;

        void renderStatus() {
            // Alternate between IP and inverter count every 8 cycles (longer display)
            if (!(mExtra % 8) && (mDisplayData->ipAddress)) {
                printText(mDisplayData->ipAddress.toString().c_str(), l_Status, 0xff);
            } else {
                // Very compact status
                if (0 == mDisplayData->nrSleeping + mDisplayData->nrProducing) {
                    printText("No Inv", l_Status, 0xff);
                } else {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "P:%d S:%d",
                             mDisplayData->nrProducing, mDisplayData->nrSleeping);
                    printText(mFmtText, l_Status, 0xff);
                }
            }
        }

        void renderPowerCompact() {
            if (mDisplayData->nrProducing > 0) {
                if (mDisplayData->totalPower > 999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.1fkW", (mDisplayData->totalPower / 1000.0));
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.0fW", mDisplayData->totalPower);

                // Left-align power, symbols on right
                setLineFont(l_TotalPower);
                mDisplay->drawStr(5 + mPixelshift, mLineYOffsets[l_TotalPower], mFmtText);
            } else {
                setLineFont(l_TotalPower);
                mDisplay->drawStr(5 + mPixelshift, mLineYOffsets[l_TotalPower], "OFF");
            }
        }

        void renderYieldsRotating() {
            // Rotate between daily and total yield every 6 seconds
            bool showDaily = ((mExtra / 6) % 2) == 0;

            setLineFont(l_YieldDay);
            if (showDaily) {
                if (mDisplayData->totalYieldDay > 999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "D:%.1fkWh", mDisplayData->totalYieldDay / 1000.0);
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "D:%.0fWh", mDisplayData->totalYieldDay);
            } else {
                if (mDisplayData->totalYieldTotal > 999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "T:%.1fMWh", mDisplayData->totalYieldTotal / 1000.0);
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "T:%.0fkWh", mDisplayData->totalYieldTotal);
            }
            // Position in bottom right area
            uint8_t x = mDispWidth - mDisplay->getStrWidth(mFmtText) - 25;
            mDisplay->drawStr(x + mPixelshift, mLineYOffsets[l_TotalPower], mFmtText);
        }

        void renderSymbolsCompact() {
            // Very simple symbols in corners
            mDisplay->setFont(u8g2_font_4x6_tf);

            // Radio symbol - bottom left
            char sym[2] = {0};
            sym[0] = mDisplayData->RadioSymbol ? 'R' : 'r';
            mDisplay->drawStr(2 + mPixelshift, mLineYOffsets[l_RSSI], sym);

            // WiFi symbol - bottom right corner
            sym[0] = mDisplayData->WifiSymbol ? 'W' : 'w';
            mDisplay->drawStr(mDispWidth - 8 + mPixelshift, mLineYOffsets[l_RSSI], sym);
        }
};