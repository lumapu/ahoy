//-----------------------------------------------------------------------------
// 2025 Ahoy, https://ahoydtu.de - 128x64 Mono Display with Manual Layout
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once
#include "Display_Mono.h"
#include "../plugin_lang.h"
#include <Wire.h>

class DisplayMono128X64 : public DisplayMono {
    public:
        DisplayMono128X64() : DisplayMono() {
            mExtra = 0;
        }

        void config(SettingDisplay *cfg) override {
            mCfg = cfg;
        }

        void init(DisplayData *displayData) override {
            u8g2_cb_t *rot = (u8g2_cb_t *)(( mCfg->rot != 0x00) ? U8G2_R2 : U8G2_R0);
            switch (mCfg->type) {
                case DISP_TYPE_T1_SSD1306_128X64:
                    #if defined(UTIL_I2C)
                        monoInit(new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(rot, 0xff), displayData);
                    #else /*UTIL_I2C*/
                        monoInit(new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(rot, 0xff, mCfg->disp_clk, mCfg->disp_data), displayData);
                    #endif /*UTIL_I2C*/
                    break;
                case DISP_TYPE_T2_SH1106_128X64:
                    #if defined(UTIL_I2C)
                        monoInit(new U8G2_SH1106_128X64_NONAME_F_HW_I2C(rot, 0xff), displayData);
                    #else /*UTIL_I2C*/
                        monoInit(new U8G2_SH1106_128X64_NONAME_F_HW_I2C(rot, 0xff, mCfg->disp_clk, mCfg->disp_data), displayData);
                    #endif /*UTIL_I2C*/
                    break;
                case DISP_TYPE_T6_SSD1309_128X64:
                default:
                    #if defined(UTIL_I2C)
                        monoInit(new U8G2_SSD1309_128X64_NONAME0_F_HW_I2C(rot, 0xff), displayData);
                    #else /*UTIL_I2C*/
                        monoInit(new U8G2_SSD1309_128X64_NONAME0_F_HW_I2C(rot, 0xff, mCfg->disp_clk, mCfg->disp_data), displayData);
                    #endif /*UTIL_I2C*/
                    break;
            }

            // Graph configuration - FIX: Verwende korrekte Line-Indizes
            switch(mCfg->graph_size) {
                case 0: graph_first_line = l_Status; graph_last_line = l_TotalPower; break;
                case 1: graph_first_line = l_TotalPower; graph_last_line = l_YieldDay; break;
                case 2: graph_first_line = l_Status; graph_last_line = l_YieldDay; break;
                case 3: graph_first_line = l_TotalPower; graph_last_line = l_YieldTotal; break;
                case 4:
                default: graph_first_line = l_Status; graph_last_line = l_YieldTotal; break;
            }

            widthShrink = (mCfg->screenSaver == 1) ? pixelShiftRange : 0;

            if (mCfg->graph_ratio > 0)
                initPowerGraph(mDispWidth - 22 - widthShrink, mLineYOffsets[graph_last_line] - mLineYOffsets[graph_first_line] - 2);
        }

        // Manual layout for 128x64 displays
        void setupDisplayLayout() override {
            // Logo/startup screen positions
            mLineYOffsets[l_Ahoy] = 20;       // "Ahoy!DTU"
            mLineYOffsets[l_Website] = 40;    // "ahoydtu.de"
            mLineYOffsets[l_Version] = 60;    // Version string

            // Runtime display positions - optimized for 128x64
            mLineYOffsets[l_Time] = 8;        // Time/Date at top
            mLineYOffsets[l_Status] = 19;     // Status/IP line
            mLineYOffsets[l_TotalPower] = 36; // Power (large font)
            mLineYOffsets[l_YieldDay] = 50;   // Daily yield
            mLineYOffsets[l_YieldTotal] = 64; // Total yield at bottom
            mLineYOffsets[l_RSSI] = 64;       // RSSI symbols (same level as total yield)
        }

        void disp() override {
            mDisplay->clearBuffer();
            calcPixelShift(pixelShiftRange);

            if (mDisplayData->nrProducing > 0 && mCfg->graph_ratio > 0)
                addPowerGraphEntry(mDisplayData->totalPower);

            // Render all content
            drawDateandTime();
            renderStatus();
            renderPower();
            renderYields();
            renderGraph();
            drawRSSI(mDisplayData->RadioRSSI, true);
            drawRSSI(mDisplayData->WifiRSSI, false);
            renderSymbols();

            mDisplay->sendBuffer();
            mExtra++;
        }

        // Display-specific implementations
        uint8_t getLineCount() const override { return l_MAX_LINES; }
        uint8_t getTimeLineIndex() const override { return l_Time; }
        uint8_t getPixelShiftRange() const override { return pixelShiftRange; }

        // Font selection for 128x64
        void setLineFont(uint8_t line) override {
            switch(line) {
                case l_Ahoy:
                    mDisplay->setFont(u8g2_font_lubB08_tf);
                    break;
                case l_Website:
                    mDisplay->setFont(u8g2_font_6x10_tf);
                    break;
                case l_Version:
                    mDisplay->setFont(u8g2_font_5x7_mf);
                    break;
                case l_TotalPower:
                    mDisplay->setFont(u8g2_font_ncenB14_tr);
                    break;
                case l_YieldDay:
                case l_YieldTotal:
                    mDisplay->setFont(u8g2_font_ncenB10_tr);
                    break;
                default:
                    mDisplay->setFont(u8g2_font_ncenB08_tr);
            }
        }

    private:
        uint8_t graph_first_line = 0;
        uint8_t graph_last_line = 0;
        const uint8_t pixelShiftRange = 11;
        uint8_t widthShrink = 0;

        void renderStatus() {
            if (!showLine(l_Status)) return;

            // Show IP every 5 cycles, otherwise inverter status
            if (!(mExtra % 5) && (mDisplayData->ipAddress)) {
                printText(mDisplayData->ipAddress.toString().c_str(), l_Status, 0xff);
            } else {
                // Inverter status with symbols
                int8_t sun_pos = -1;
                int8_t moon_pos = -1;

                if (0 == mDisplayData->nrSleeping + mDisplayData->nrProducing) {
                    printText(STR_NO_INVERTER, l_Status, 0xff);
                } else if (0 == mDisplayData->nrSleeping) {
                    printText("  ", l_Status, 0xff);
                    sun_pos = 0;
                } else if (0 == mDisplayData->nrProducing) {
                    printText("  ", l_Status, 0xff);
                    moon_pos = 0;
                } else {
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%2d", mDisplayData->nrProducing);
                    sun_pos = mDisplay->getStrWidth(mFmtText) + 1;
                    snprintf(mFmtText+2, DISP_FMT_TEXT_LEN-2, "   %2d", mDisplayData->nrSleeping);
                    moon_pos = mDisplay->getStrWidth(mFmtText) + 1;
                    snprintf(mFmtText+7, DISP_FMT_TEXT_LEN-7, " ");
                    printText(mFmtText, l_Status, 0xff);
                }

                // Render symbols
                if (sun_pos != -1 || moon_pos != -1) {
                    uint8_t pos = (mDispWidth - mDisplay->getStrWidth(mFmtText)) / 2;
                    mDisplay->setFont(u8g2_font_ncenB08_symbols8_ahoy);
                    if (sun_pos != -1)
                        mDisplay->drawStr(pos + sun_pos + mPixelshift, mLineYOffsets[l_Status], "G");
                    if (moon_pos != -1)
                        mDisplay->drawStr(pos + moon_pos + mPixelshift, mLineYOffsets[l_Status], "H");
                }
            }
        }

        void renderPower() {
            if (!showLine(l_TotalPower)) return;

            if (mDisplayData->nrProducing > 0) {
                if (mDisplayData->totalPower > 9999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.2f kW", (mDisplayData->totalPower / 1000.0));
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.0f W", mDisplayData->totalPower);
                printText(mFmtText, l_TotalPower, 0xff);
            } else {
                printText(STR_OFFLINE, l_TotalPower, 0xff);
            }
        }

        void renderYields() {
            if (showLine(l_YieldDay)) {
                // Symbols
                mDisplay->setFont(u8g2_font_ncenB10_symbols10_ahoy);
                mDisplay->drawStr(16 + mPixelshift, mLineYOffsets[l_YieldDay], "I");
                mDisplay->drawStr(16 + mPixelshift, mLineYOffsets[l_YieldTotal], "D");

                // Daily yield
                if (mDisplayData->totalYieldDay > 9999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.2f kWh", mDisplayData->totalYieldDay / 1000.0);
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.0f Wh", mDisplayData->totalYieldDay);
                printText(mFmtText, l_YieldDay, 0xff);
            }

            if (showLine(l_YieldTotal)) {
                // Total yield
                if (mDisplayData->totalYieldTotal > 9999.0)
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.2f MWh", mDisplayData->totalYieldTotal / 1000.0);
                else
                    snprintf(mFmtText, DISP_FMT_TEXT_LEN, "%.0f kWh", mDisplayData->totalYieldTotal);
                printText(mFmtText, l_YieldTotal, 0xff);
            }
        }

        void renderGraph() {
            if ((mCfg->graph_ratio > 0) && (mDispSwitchState == DispSwitchState::GRAPH)) {
                plotPowerGraph((mDispWidth - mPgWidth) / 2 + mPixelshift, mLineYOffsets[graph_last_line] - 1);
            }
        }

        void renderSymbols() {
            mDisplay->setFont(u8g2_font_ncenB10_symbols10_ahoy);
            char sym[] = " ";

            // Radio symbol
            sym[0] = mDisplayData->RadioSymbol ? 'A' : 'E';
            mDisplay->drawStr((widthShrink / 2) + mPixelshift, mLineYOffsets[l_RSSI], sym);

            // WiFi/MQTT symbol
            if (mDisplayData->MQTTSymbol)
                sym[0] = 'J'; // MQTT
            else
                sym[0] = mDisplayData->WifiSymbol ? 'B' : 'F'; // WiFi
            mDisplay->drawStr(mDispWidth - mDisplay->getStrWidth(sym) - (widthShrink / 2) + mPixelshift, mLineYOffsets[l_RSSI], sym);
        }

        bool showLine(uint8_t line) {
            return ((mDispSwitchState == DispSwitchState::TEXT) || ((line < graph_first_line) || (line > graph_last_line)));
        }
};