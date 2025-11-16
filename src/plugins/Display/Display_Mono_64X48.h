//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de - 64x48 Mono Display with Manual Layout
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include "Display_Mono.h"
#include "../plugin_lang.h"
#include <Wire.h>

class DisplayMono64X48 : public DisplayMono {
    public:
        DisplayMono64X48() : DisplayMono() {
            mExtra = 0;
        }

        void config(SettingDisplay *cfg) override {
            mCfg = cfg;
        }

        void init(DisplayData *displayData) override {
            u8g2_cb_t *rot = (u8g2_cb_t *)(( mCfg->rot != 0x00) ? U8G2_R2 : U8G2_R0);

            // 64x48 SSD1306
            #if defined(UTIL_I2C)
                monoInit(new U8G2_SSD1306_64X48_ER_F_HW_I2C(rot, 0xff), displayData);
            #else /*UTIL_I2C*/
                monoInit(new U8G2_SSD1306_64X48_ER_F_HW_I2C(rot, 0xff, mCfg->disp_clk, mCfg->disp_data), displayData);
            #endif /*UTIL_I2C*/

            widthShrink = (mCfg->screenSaver == 1) ? pixelShiftRange : 0;

            // No graph for small display - space too limited
            if (mCfg->graph_ratio > 0) {
                mCfg->graph_ratio = 0; // Force disable graph
            }
        }

        // Manual layout for 64x48 displays - very compact
        void setupDisplayLayout() override {
            // Logo/startup screen positions - very compact
            mLineYOffsets[l_Website] = 30;   // "ahoydtu.de"
            mLineYOffsets[l_Ahoy] = 15;      // "Ahoy!DTU"
            mLineYOffsets[l_Version] = 45;   // Version string

            // Runtime display positions - minimal info only
            mLineYOffsets[l_Time] = 8;       // Top line - very compact
            mLineYOffsets[l_Status] = 18;    // Middle - rotating info
            mLineYOffsets[l_TotalPower] = 32; // Power value
            mLineYOffsets[l_YieldDay] = 42;   // Rotating yield info
            mLineYOffsets[l_YieldTotal] = 48; // Off-screen usually
            mLineYOffsets[l_RSSI] = 48;      // Bottom symbols
        }

        void disp() override {
            mDisplay->clearBuffer();
            calcPixelShift(pixelShiftRange);

            // Very compact display - rotate information
            drawDateandTimeCompact();
            renderStatusRotating();
            renderPowerSmall();
            renderYieldsRotatingSmall();
            renderSymbolsMinimal();

            mDisplay->sendBuffer();
            mExtra++;
        }

        // Display-specific implementations
        uint8_t getLineCount() const override { return l_MAX_LINES; }
        uint8_t getTimeLineIndex() const override { return l_Time; }
        uint8_t getPixelShiftRange() const override { return pixelShiftRange; }

        // Very compact font selection for 64x48
        void setLineFont(uint8_t line) override {
            switch(line) {
                case l_Ahoy:
                    mDisplay->setFont(u8g2_font_5x7_tf);
                    break;
                case l_Website:
                    mDisplay->setFont(u8g2_font_4x6_tf);
                    break;
                case l_Version:
                    mDisplay->setFont(u8g2_font_4x6_tf);
                    break;
                case l_TotalPower:
                    mDisplay->setFont(u8g2_font_6x10_tf); // Small but readable
                    break;
                case l_YieldDay:
                case l_YieldTotal:
                    mDisplay->setFont(u8g2_font_4x6_tf);
                    break;
                default:
                    mDisplay->setFont(u8g2_font_4x6_tf); // Very compact default
            }
        }

    private:
        const uint8_t pixelShiftRange = 3; // Very small range for tiny display
        uint8_t widthShrink = 0;

        void drawDateandTimeCompact() {
            if (0 != mDisplayData->utcTs) {
                // Show only time, no date due to space constraints
                tmElements_t tm;
                breakTime(mDisplayData->utcTs, tm);
                snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%02d:%02d", tm.Hour, tm.Minute);
                printText(mFmtText, l_Time, 0xff);
            }
        }

        void renderStatusRotating() {
            // Rotate between different info every 4 seconds
            uint8_t mode = (mExtra / 4) % 3;

            switch(mode) {
                case 0: // IP address (last octet only)
                    if (mDisplayData->ipAddress) {
                        String ip = mDisplayData->ipAddress.toString();
                        int lastDot = ip.lastIndexOf('.');
                        if (lastDot >= 0) {
                            snprintf(mFmtText, DISP_FMT_TEXT_LEN, ".%s", ip.substring(lastDot + 1).c_str());
                        } else {
                            snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%s", ip.c_str());
                        }
                        printText(mFmtText, l_Status, 0xff);
                    }
                    break;

                case 1: // Inverter status
                    if (0 == mDisplayData->nrSleeping + mDisplayData->nrProducing) {
                        printText("NoInv", l_Status, 0xff);
                    } else {
                        snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%d|%d",
                                 mDisplayData->nrProducing, mDisplayData->nrSleeping);
                        printText(mFmtText, l_Status, 0xff);
                    }
                    break;

                case 2: // Connection status
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%s%s%s",
                             mDisplayData->WifiSymbol ? "W" : "w",
                             mDisplayData->RadioSymbol ? "R" : "r",
                             mDisplayData->MQTTSymbol ? "M" : "");
                    printText(mFmtText, l_Status, 0xff);
                    break;
            }
        }

        void renderPowerSmall() {
            if (mDisplayData->nrProducing > 0) {
                if (mDisplayData->totalPower > 999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.1fkW", (mDisplayData->totalPower / 1000.0));
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.0fW", mDisplayData->totalPower);
                printText(mFmtText, l_TotalPower, 0xff);
            } else {
                printText("OFF", l_TotalPower, 0xff);
            }
        }

        void renderYieldsRotatingSmall() {
            // Rotate between daily and total yield every 6 seconds
            bool showDaily = ((mExtra / 6) % 2) == 0;

            if (showDaily) {
                if (mDisplayData->totalYieldDay > 999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "D%.1fk", mDisplayData->totalYieldDay / 1000.0);
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "D%.0f", mDisplayData->totalYieldDay);
            } else {
                if (mDisplayData->totalYieldTotal > 999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "T%.0fk", mDisplayData->totalYieldTotal);
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "T%.0f", mDisplayData->totalYieldTotal);
            }
            printText(mFmtText, l_YieldDay, 0xff);
        }

        void renderSymbolsMinimal() {
            // Minimal symbols - just basic indicators
            mDisplay->setFont(u8g2_font_4x6_tf);

            char sym[2] = {0};

            // Show connection quality as single character bottom left
            if (mDisplayData->RadioRSSI > -60) {
                sym[0] = '*'; // Good (using * instead of unicode)
            } else if (mDisplayData->RadioRSSI > -80) {
                sym[0] = 'o'; // Medium
            } else {
                sym[0] = '.'; // Poor
            }
            mDisplay->drawStr(1 + mPixelshift, mLineYOffsets[l_RSSI], sym);

            // WiFi quality bottom right
            if (mDisplayData->WifiRSSI > -60) {
                sym[0] = '*'; // Good
            } else if (mDisplayData->WifiRSSI > -80) {
                sym[0] = 'o'; // Medium
            } else {
                sym[0] = '.'; // Poor
            }
            mDisplay->drawStr(mDispWidth - 6 + mPixelshift, mLineYOffsets[l_RSSI], sym);
        }
};