//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de - 84x48 Mono Display with Manual Layout (PCD8544)
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include "Display_Mono.h"
#include "../plugin_lang.h"
#include <Wire.h>

class DisplayMono84X48 : public DisplayMono {
    public:
        DisplayMono84X48() : DisplayMono() {
            mExtra = 0;
        }

        void config(SettingDisplay *cfg) override {
            mCfg = cfg;
        }

        void init(DisplayData *displayData) override {
            u8g2_cb_t *rot = (u8g2_cb_t *)(( mCfg->rot != 0x00) ? U8G2_R2 : U8G2_R0);

            // PCD8544 (Nokia 5110 style)
            monoInit(new U8G2_PCD8544_84X48_F_4W_SW_SPI(rot, mCfg->disp_clk, mCfg->disp_data,
                      mCfg->disp_cs, mCfg->disp_dc, mCfg->disp_reset), displayData);

            widthShrink = (mCfg->screenSaver == 1) ? pixelShiftRange : 0;

            // Limited graph support for medium size display
            if (mCfg->graph_ratio > 0)
                initPowerGraph(mDispWidth - 15 - widthShrink, 15); // Small graph area
        }

        // Manual layout for 84x48 displays
        void setupDisplayLayout() override {
            // Logo/startup screen positions
            mLineYOffsets[l_Website] = 30;   // "ahoydtu.de"
            mLineYOffsets[l_Ahoy] = 15;      // "Ahoy!DTU"
            mLineYOffsets[l_Version] = 45;   // Version string

            // Runtime display positions - medium size
            mLineYOffsets[l_Time] = 8;       // Top line
            mLineYOffsets[l_Status] = 18;    // Status/IP
            mLineYOffsets[l_TotalPower] = 32; // Main power value
            mLineYOffsets[l_YieldDay] = 42;   // Daily yield
            mLineYOffsets[l_YieldTotal] = 48; // Total yield (tight)
            mLineYOffsets[l_RSSI] = 48;      // Symbols on bottom
        }

        void disp() override {
            mDisplay->clearBuffer();
            calcPixelShift(pixelShiftRange);

            if (mDisplayData->nrProducing > 0 && mCfg->graph_ratio > 0)
                addPowerGraphEntry(mDisplayData->totalPower);

            // Render medium-sized content
            drawDateandTime();
            renderStatus();
            renderPowerMedium();
            renderYieldsMedium();
            renderGraph();
            renderSymbolsMedium();

            mDisplay->sendBuffer();
            mExtra++;
        }

        // Display-specific implementations
        uint8_t getLineCount() const override { return l_MAX_LINES; }
        uint8_t getTimeLineIndex() const override { return l_Time; }
        uint8_t getPixelShiftRange() const override { return pixelShiftRange; }

        // Medium-sized font selection for 84x48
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
                    mDisplay->setFont(u8g2_font_ncenB08_tr); // Medium size
                    break;
                case l_YieldDay:
                case l_YieldTotal:
                    mDisplay->setFont(u8g2_font_5x7_tf);
                    break;
                default:
                    mDisplay->setFont(u8g2_font_5x7_tf); // Compact default
            }
        }

    private:
        const uint8_t pixelShiftRange = 5; // Small range for medium display
        uint8_t widthShrink = 0;

        void renderStatus() {
            // Alternate between IP and status every 6 cycles
            if (!(mExtra % 6) && (mDisplayData->ipAddress)) {
                // Show only last IP octet to save space
                String ip = mDisplayData->ipAddress.toString();
                int lastDot = ip.lastIndexOf('.');
                if (lastDot >= 0) {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "...%s", ip.substring(lastDot + 1).c_str());
                } else {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%s", ip.c_str());
                }
                printText(mFmtText, l_Status, 0xff);
            } else {
                // Compact status
                if (0 == mDisplayData->nrSleeping + mDisplayData->nrProducing) {
                    printText("No Inv", l_Status, 0xff);
                } else {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%d/%d",
                             mDisplayData->nrProducing, mDisplayData->nrSleeping);
                    printText(mFmtText, l_Status, 0xff);
                }
            }
        }

        void renderPowerMedium() {
            if (!showLine(l_TotalPower)) return;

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

        void renderYieldsMedium() {
            if (showLine(l_YieldDay)) {
                // Compact yield display - alternate every 4 cycles
                bool showDaily = ((mExtra / 4) % 2) == 0;

                if (showDaily) {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "D %.0fWh", mDisplayData->totalYieldDay);
                    printText(mFmtText, l_YieldDay, 0xff);
                } else {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "T %.0fkWh", mDisplayData->totalYieldTotal);
                    printText(mFmtText, l_YieldTotal, 0xff);
                }
            }
        }

        void renderGraph() {
            if ((mCfg->graph_ratio > 0) && (mDispSwitchState == DispSwitchState::GRAPH)) {
                plotPowerGraph(5 + mPixelshift, mLineYOffsets[l_YieldTotal] - 2);
            }
        }

        void renderSymbolsMedium() {
            mDisplay->setFont(u8g2_font_4x6_tf);

            // Radio symbol - bottom left
            char sym[2] = {0};
            sym[0] = mDisplayData->RadioSymbol ? 'R' : 'r';
            mDisplay->drawStr(2 + mPixelshift, mLineYOffsets[l_RSSI], sym);

            // WiFi symbol - bottom right
            sym[0] = mDisplayData->WifiSymbol ? 'W' : 'w';
            mDisplay->drawStr(mDispWidth - 8 + mPixelshift, mLineYOffsets[l_RSSI], sym);

            // MQTT indicator if connected
            if (mDisplayData->MQTTSymbol) {
                sym[0] = 'M';
                mDisplay->drawStr(mDispWidth - 16 + mPixelshift, mLineYOffsets[l_RSSI], sym);
            }
        }

        bool showLine(uint8_t line) {
            return ((mDispSwitchState == DispSwitchState::TEXT) || (line < 3) || (line > 4));
        }
};