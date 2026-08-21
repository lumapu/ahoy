//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64)

//-----------------------------------------------------------------------------
// Ahoy DTU - SH1106 OLED Display Implementation
// Thread-safe, Non-blocking, Adafruit GFX based
// Adapted from SSD1309 for SH1106 controller with page addressing
//-----------------------------------------------------------------------------

#include "plugins/display/Display_SH1106.h"
#include "plugins/display/imagedata.h"
#include "utils/helper.h"
#include "version.h"
#include "plugins/plugin_lang.h"

// Include Adafruit GFX Fonts
#include <Fonts/FreeSans12pt7b.h>

//-----------------------------------------------------------------------------
// Display Region Definitions (optimized for 128x64)
//-----------------------------------------------------------------------------
const DisplaySH1106::DisplayRegion DisplaySH1106::HEADER_REGION = {0, 0, 128, 10};
const DisplaySH1106::DisplayRegion DisplaySH1106::POWER_REGION = {10, 10, 108, 24};
const DisplaySH1106::DisplayRegion DisplaySH1106::WIFI_REGION = {0, 10, 10, 24};
const DisplaySH1106::DisplayRegion DisplaySH1106::RADIO_REGION = {118, 10, 10, 24};
const DisplaySH1106::DisplayRegion DisplaySH1106::DAILY_REGION = {0, 34, 128, 10};
const DisplaySH1106::DisplayRegion DisplaySH1106::TOTAL_REGION = {0, 44, 128, 10};
const DisplaySH1106::DisplayRegion DisplaySH1106::STATUS_REGION = {0, 54, 128, 10};

//-----------------------------------------------------------------------------
// I2C Interface Implementation
//-----------------------------------------------------------------------------
SH1106_I2C::SH1106_I2C(uint8_t addr, TwoWire* wire)
    : mI2CAddr(addr), mWire(wire) {
}

bool SH1106_I2C::begin() {
    mWire->begin();
    return true;
}

void SH1106_I2C::sendCommand(uint8_t cmd) {
    mWire->beginTransmission(mI2CAddr);
    mWire->write(SH1106_I2C_CMD);
    mWire->write(cmd);
    mWire->endTransmission();
}

void SH1106_I2C::sendData(const uint8_t* data, size_t len) {
    // Send in chunks to avoid I2C buffer overflow
    constexpr size_t CHUNK_SIZE = 16;

    for (size_t i = 0; i < len; i += CHUNK_SIZE) {
        size_t chunk = (len - i > CHUNK_SIZE) ? CHUNK_SIZE : (len - i);

        mWire->beginTransmission(mI2CAddr);
        mWire->write(SH1106_I2C_DATA);

        for (size_t j = 0; j < chunk; j++) {
            mWire->write(data[i + j]);
        }

        mWire->endTransmission();

        // Yield for other tasks in long transfers
        if (i + CHUNK_SIZE < len) {
#ifdef ESP32
            vTaskDelay(1);
#else
            yield();
#endif
        }
    }
}

void SH1106_I2C::end() {
    // Nothing to do for I2C
}

//-----------------------------------------------------------------------------
// SH1106 Display Driver Implementation
//-----------------------------------------------------------------------------
SH1106_Display::SH1106_Display(SH1106_Interface* interface)
    : Adafruit_GFX(SH1106_DISPLAY_WIDTH, SH1106_DISPLAY_HEIGHT)
    , mInterface(interface)
    , mBuffer(nullptr) {

    mBuffer = static_cast<uint8_t*>(malloc(SH1106_BUFFER_SIZE));
    if (mBuffer) {
        clearBuffer();
    }
}

SH1106_Display::~SH1106_Display() {
    if (mBuffer) {
        free(mBuffer);
        mBuffer = nullptr;
    }
}

bool SH1106_Display::begin() {
    if (!mInterface || !mBuffer) {
        return false;
    }

//  delay(50) // eventuell nötig beim SH1106

    if (!mInterface->begin()) {
        return false;
    }

    // SH1106 Initialization sequence (different from SSD1309)
    mInterface->sendCommand(SH1106_DISPLAYOFF);

    mInterface->sendCommand(SH1106_SETDISPLAYCLOCKDIV);
    mInterface->sendCommand(0x80);

    mInterface->sendCommand(SH1106_SETMULTIPLEX);
    mInterface->sendCommand(SH1106_DISPLAY_HEIGHT - 1);

    mInterface->sendCommand(SH1106_SETDISPLAYOFFSET);
    mInterface->sendCommand(0x0);

    mInterface->sendCommand(SH1106_SETSTARTLINE | 0x0);

    mInterface->sendCommand(SH1106_CHARGEPUMP);
    mInterface->sendCommand(0x14);

    // SH1106 uses Page Addressing Mode (different from SSD1309)
    mInterface->sendCommand(SH1106_MEMORYMODE);
    mInterface->sendCommand(0x02);  // Page addressing mode for SH1106

    mInterface->sendCommand(SH1106_SEGREMAP | 0x1);
    mInterface->sendCommand(SH1106_COMSCANDEC);

    mInterface->sendCommand(SH1106_SETCOMPINS);
    mInterface->sendCommand(0x12);

    mInterface->sendCommand(SH1106_SETCONTRAST);
    mInterface->sendCommand(0x80);

    mInterface->sendCommand(SH1106_SETPRECHARGE);
    mInterface->sendCommand(0x22);

    mInterface->sendCommand(SH1106_SETVCOMDETECT);
    mInterface->sendCommand(0x40);

    mInterface->sendCommand(SH1106_DISPLAYALLON_RESUME);
    mInterface->sendCommand(SH1106_NORMALDISPLAY);

    mInterface->sendCommand(SH1106_DISPLAYON);

    return true;
}

void SH1106_Display::setPageAddress(uint8_t page) {
    if (page < 8) {  // SH1106 has 8 pages (0-7)
        mInterface->sendCommand(SH1106_SETPAGE | page);
    }
}

void SH1106_Display::setColumnAddress(uint8_t column) {
    // SH1106 has column offset of 2
    uint8_t col = static_cast<uint8_t>(column + COLUMN_OFFSET);
    if (col < 132) {  // SH1106 has 132 columns (0-131)
        mInterface->sendCommand(SH1106_SETLOWCOLUMN | (col & 0x0F));
        mInterface->sendCommand(SH1106_SETHIGHCOLUMN | ((col >> 4) & 0x0F));
    }
}

void SH1106_Display::display() {
    if (!mInterface || !mBuffer) return;

    // SH1106 uses page-by-page addressing (different from SSD1309)
    for (uint8_t page = 0; page < 8; page++) {
        setPageAddress(page);
        setColumnAddress(0);

        // Send one page (128 bytes) at a time
        uint16_t pageOffset = static_cast<uint16_t>(page * SH1106_DISPLAY_WIDTH);
        mInterface->sendData(&mBuffer[pageOffset], SH1106_DISPLAY_WIDTH);

        // Yield between pages for other tasks
#ifdef ESP32
        if (page < 7) vTaskDelay(1);
#else
        if (page < 7) yield();
#endif
    }
}

void SH1106_Display::clearDisplay() {
    clearBuffer();
    display();
}

void SH1106_Display::clearBuffer() {
    if (mBuffer) {
        memset(mBuffer, 0, SH1106_BUFFER_SIZE);
    }
}

void SH1106_Display::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (!mBuffer) {
        return;
    }

    if (x < 0 || y < 0 || x >= width() || y >= height()) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SH1106: Pixel out of bounds: (%d,%d), rotation=%d", x, y, getRotation());
        #endif
        return;
    }

    switch (getRotation() & 0x3) {
        case 2:
            x = SH1106_DISPLAY_WIDTH - x - 1;
            y = SH1106_DISPLAY_HEIGHT - y - 1;
            break;
        default:
            break;
    }

    if (x < 0 || y < 0 || x >= SH1106_DISPLAY_WIDTH || y >= SH1106_DISPLAY_HEIGHT) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SH1106: Rotated pixel out of bounds: (%d,%d), rotation=%d", x, y, getRotation());
        #endif
        return;
    }

    uint16_t index = static_cast<uint16_t>(x + (y / 8) * SH1106_DISPLAY_WIDTH);
    if (index >= SH1106_BUFFER_SIZE) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SH1106: Buffer index overflow: %d >= %d", index, SH1106_BUFFER_SIZE);
        #endif
        return;
    }

    uint8_t bit = static_cast<uint8_t>(1 << (y & 7));

    if (color == SH1106_WHITE) {
        mBuffer[index] |= bit;
    } else {
        mBuffer[index] &= static_cast<uint8_t>(~bit);
    }
}

bool SH1106_Display::getPixel(int16_t x, int16_t y) const {
    if (!mBuffer || x < 0 || y < 0 || x >= width() || y >= height()) {
        return false;
    }

    switch (getRotation() & 0x3) {
        case 2:
            x = SH1106_DISPLAY_WIDTH - x - 1;
            y = SH1106_DISPLAY_HEIGHT - y - 1;
            break;
        default:
            break;
    }

    if (x < 0 || y < 0 || x >= SH1106_DISPLAY_WIDTH || y >= SH1106_DISPLAY_HEIGHT) {
        return false;
    }

    uint16_t index = static_cast<uint16_t>(x + (y / 8) * SH1106_DISPLAY_WIDTH);
    uint8_t bit = static_cast<uint8_t>(1 << (y & 7));

    return (mBuffer[index] & bit) != 0;
}

void SH1106_Display::setContrast(uint8_t contrast) {
    if (mInterface) {
        mInterface->sendCommand(SH1106_SETCONTRAST);
        mInterface->sendCommand(contrast);
    }
}

void SH1106_Display::setPowerSave(bool enable) {
    if (mInterface) {
        mInterface->sendCommand(enable ? SH1106_DISPLAYOFF : SH1106_DISPLAYON);
    }
}

void SH1106_Display::setDisplayOn(bool on) {
    setPowerSave(!on);
}

//-----------------------------------------------------------------------------
// Main Display Controller Implementation
//-----------------------------------------------------------------------------
DisplaySH1106::DisplaySH1106()
    : mUpdateRequested(false)
    , mAsyncStep(AsyncUpdateStep::IDLE)
    , mDisplayMutex(nullptr)
    , mDisplay(nullptr)
    , mInterface(nullptr)
    , mRotation(0)
    , mPowerSaveEnabled(false)
    , mPixelShiftEnabled(false)
    , mContrast(128)
    , mPirPin(-1)
    , mDisplayActive(true)
    , mLastMotionTime(0)
    , mPixelShiftX(0)
    , mPixelShiftY(0)
    , mLastPixelShiftTime(0)
    , mApp(nullptr)
    , mLastUpdateTime(0)
#ifdef ESP32
    , mTaskHandle(nullptr)
#endif
{
    memset(&mUpdateFlags, 0, sizeof(mUpdateFlags));

#ifdef ESP32
    mDisplayMutex = xSemaphoreCreateMutex();
#endif
}

DisplaySH1106::~DisplaySH1106() {
#ifdef ESP32
    if (mTaskHandle) {
        vTaskDelete(mTaskHandle);
        mTaskHandle = nullptr;
    }

    if (mDisplayMutex) {
        vSemaphoreDelete(mDisplayMutex);
        mDisplayMutex = nullptr;
    }
#endif

    if (mDisplay) {
        delete mDisplay;
        mDisplay = nullptr;
    }

    if (mInterface) {
        delete mInterface;
        mInterface = nullptr;
    }
}

void DisplaySH1106::init(uint8_t displayType, int8_t pin1, int8_t pin2, int8_t pin3, int8_t pin4, int8_t pin5) {
    if (mInterface) {
        delete mInterface;
        mInterface = nullptr;
    }

    if (mDisplay) {
        delete mDisplay;
        mDisplay = nullptr;
    }

    #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
    Log.info(DebugPrint::Function::Display, "SH1106: init called with type=%d, pin1=%d, pin2=%d (0x%02X)", displayType, pin1, pin2, pin3);
    #endif

    if (displayType == DISP_TYPE_T2_SH1106_128X64) {
        // I2C Mode: pin1=SDA, pin2=SCL, pin3=I2C_ADDR (optional)
        uint8_t i2cAddr = (pin3 >= 0) ? static_cast<uint8_t>(pin3) : 0x3C;

#ifdef ESP32
        if (pin1 >= 0 && pin2 >= 0) {
            Wire.begin(pin1, pin2);
        } else {
            Wire.begin();
        }
#else
        Wire.begin();
#endif

        mInterface = new SH1106_I2C(i2cAddr, &Wire);

    } else {
        return; // Only I2C supported for SH1106
    }

    mDisplay = new SH1106_Display(mInterface);
    if (!mDisplay->begin()) {
        delete mDisplay;
        mDisplay = nullptr;
        delete mInterface;
        mInterface = nullptr;
        return;
    }

    mDisplay->setRotation(mRotation);
    mDisplay->setContrast(mContrast);

    mDisplay->clearDisplay();
    renderBootScreen();

#ifdef ESP32
    xTaskCreatePinnedToCore(
        displayTaskWrapper,
        "sh1106_display",
        TASK_STACK_SIZE,
        this,
        TASK_PRIORITY,
        &mTaskHandle,
        TASK_CORE
    );
#endif
}

#ifdef ESP32
void DisplaySH1106::displayTaskWrapper(void* parameter) {
    static_cast<DisplaySH1106*>(parameter)->displayTask();
}

void DisplaySH1106::displayTask() {
    TickType_t lastWakeTime = xTaskGetTickCount();

    while (true) {
        bool motionDetected = motionSensorActive();
        loop(motionDetected);

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
    }
}
#endif

void DisplaySH1106::config(uint8_t rotation, bool enPowerSave, bool enablePixelShift, uint8_t contrast) {
    mRotation = rotation;
    mPowerSaveEnabled = enPowerSave;
    mPixelShiftEnabled = enablePixelShift;
    mContrast = contrast;

    if (mDisplay) {
        mDisplay->setRotation(mRotation);
        mDisplay->setContrast(mContrast);
    }
}

void DisplaySH1106::setMotionSensor(int8_t pirPin) {
    mPirPin = pirPin;
    if (mPirPin >= 0) {
        pinMode(mPirPin, INPUT);
    }
}

void DisplaySH1106::setApp(IApp* app) {
    mApp = app;
}

void DisplaySH1106::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
                                       uint8_t isprod, String ip, bool networkConnected, String deviceName,
                                       int16_t wifiRSSI, int8_t radioQuality) {
#ifdef ESP32
    if (mDisplayMutex && xSemaphoreTake(mDisplayMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
#endif
        mPendingData.totalPower = totalPower;
        mPendingData.totalYieldDay = totalYieldDay;
        mPendingData.totalYieldTotal = totalYieldTotal;
        mPendingData.isprod = isprod;
        mPendingData.ip = ip;
        mPendingData.deviceName = deviceName;
        mPendingData.networkConnected = networkConnected;
        mPendingData.wifiRSSI = wifiRSSI;
        mPendingData.radioQuality = radioQuality;

        mUpdateRequested.store(true);

#ifdef ESP32
        xSemaphoreGive(mDisplayMutex);
    }
#endif
}

bool DisplaySH1106::loop(bool motionDetected) {
    if (!mDisplay) return false;

    updateDisplayPower();

    if (mPixelShiftEnabled) {
        calculatePixelShift();
    }

    processAsyncUpdate();

    return true;
}

void DisplaySH1106::processAsyncUpdate() {
    uint32_t currentTime = millis();
    if (!mUpdateRequested.load()) {
        return;
    }

    if (currentTime - mLastUpdateTime < MIN_UPDATE_INTERVAL_MS) {
        return;
    }

#ifdef ESP32
    if (mDisplayMutex && xSemaphoreTake(mDisplayMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
#endif
        // *** Pixel-Shift Check NACH Mutex-Lock ***
        static int8_t lastKnownShiftX = 0;
        static int8_t lastKnownShiftY = 0;

        if (mPixelShiftX != lastKnownShiftX || mPixelShiftY != lastKnownShiftY) {
            resetAsyncState();
            mUpdateFlags.complete = true;
            mUpdateRequested.store(true);

            lastKnownShiftX = mPixelShiftX;
            lastKnownShiftY = mPixelShiftY;
        }

        AsyncUpdateStep currentStep = mAsyncStep.load();

        switch (currentStep) {
            case AsyncUpdateStep::IDLE:
                mAsyncStep.store(AsyncUpdateStep::CHECK_CHANGES);
                break;

            case AsyncUpdateStep::CHECK_CHANGES:
                if (checkForChanges()) {
                    mAsyncStep.store(AsyncUpdateStep::CLEAR_REGIONS);
                } else {
                    resetAsyncState();
                }
                break;

            case AsyncUpdateStep::CLEAR_REGIONS:
                if (mUpdateFlags.complete) {
                    mDisplay->clearBuffer();
                } else {
                    if (mUpdateFlags.header) clearRegion(HEADER_REGION);
                    if (mUpdateFlags.power) clearRegion(POWER_REGION);
                    if (mUpdateFlags.daily) clearRegion(DAILY_REGION);
                    if (mUpdateFlags.total) clearRegion(TOTAL_REGION);
                    if (mUpdateFlags.status) clearRegion(STATUS_REGION);
                }
                mAsyncStep.store(AsyncUpdateStep::RENDER_CONTENT);
                break;

            case AsyncUpdateStep::RENDER_CONTENT:
                if (mUpdateFlags.header || mUpdateFlags.complete) renderHeader();
                if (mUpdateFlags.power || mUpdateFlags.complete) renderPower();
                if (mUpdateFlags.daily || mUpdateFlags.complete) renderDailyEnergy();
                if (mUpdateFlags.total || mUpdateFlags.complete) renderTotalEnergy();
                if (mUpdateFlags.status || mUpdateFlags.complete) renderStatus();
                if (mUpdateFlags.wifi || mUpdateFlags.complete) renderWifiRSSI();
                if (mUpdateFlags.radio || mUpdateFlags.complete) renderRadioRSSI();

                mAsyncStep.store(AsyncUpdateStep::DISPLAY_UPDATE);
                break;

            case AsyncUpdateStep::DISPLAY_UPDATE:
                mDisplay->display();
                mLastUpdateTime = currentTime;
                mAsyncStep.store(AsyncUpdateStep::COMPLETE);
                break;

            case AsyncUpdateStep::COMPLETE:
                resetAsyncState();
                break;
        }

#ifdef ESP32
        xSemaphoreGive(mDisplayMutex);
    }
#endif

    // Yield nach Mutex-Release
#ifdef ESP32
    vTaskDelay(1);
#else
    yield();
#endif
}

bool DisplaySH1106::isAsyncUpdateActive() const {
    return mAsyncStep.load() != AsyncUpdateStep::IDLE;
}

//-----------------------------------------------------------------------------
// Render Functions
//-----------------------------------------------------------------------------
void DisplaySH1106::renderBootScreen() {
    if (!mDisplay) return;

    mDisplay->clearBuffer();

    mDisplay->drawBitmap(64, 0, logo_64x64, 64, 64, SH1106_WHITE);

    setSmallFont();
    mDisplay->setTextColor(SH1106_WHITE);

    const char* bootText = "Ahoy DTU";
    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(bootText, 0, 0, &x1, &y1, &w, &h);
    int16_t text_x = static_cast<int16_t>((SH1106_DISPLAY_WIDTH - 64 - w) / 2);
    int16_t text_y = (SH1106_DISPLAY_HEIGHT / 2) - 25;

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(bootText);

    const char* urlText = "ahoydtu.de";
    mDisplay->getTextBounds(urlText, 0, 0, &x1, &y1, &w, &h);
    text_x = static_cast<int16_t>((SH1106_DISPLAY_WIDTH - 64 - w) / 2);
    text_y = (SH1106_DISPLAY_HEIGHT / 2) - 3;

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(urlText);

    const char* versionText = VERSION_STRING;
    mDisplay->getTextBounds(versionText, 0, 0, &x1, &y1, &w, &h);
    text_x = static_cast<int16_t>((SH1106_DISPLAY_WIDTH - 64 - w) / 2);
    text_y = (SH1106_DISPLAY_HEIGHT / 2) + 19;

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(versionText);

    mDisplay->display();
}

void DisplaySH1106::renderHeader() {
    if (!mDisplay) return;

    clearRegion(HEADER_REGION);

    int16_t x = static_cast<int16_t>(HEADER_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(HEADER_REGION.y + mPixelShiftY);

    setSmallFont();
    mDisplay->setTextColor(SH1106_WHITE);

    String headerText;

    // Header toggle logic - check every 60 seconds
    uint32_t currentTime = millis();
    static uint32_t lastHeaderToggle = 0;
    static bool showDeviceName = false;

    if (currentTime - lastHeaderToggle > 60000) {  // 60 seconds
        showDeviceName = !showDeviceName;
        lastHeaderToggle = currentTime;
    }

    // Header text priority logic
    if (!mPendingData.networkConnected) {
        headerText = STR_NO_WIFI;  // Priority 1: No connection
    } else if (showDeviceName && mPendingData.deviceName.length() > 0) {
        headerText = mPendingData.deviceName;  // Priority 2: Device name when toggled
    } else {
        headerText = mPendingData.ip;  // Priority 3: IP address
    }

    // Center text in header region
    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(headerText, 0, 0, &x1, &y1, &w, &h);
    int16_t text_x = static_cast<int16_t>(x + (HEADER_REGION.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(y + 1);

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(headerText);

    mCachedData.ip = mPendingData.ip;
    mCachedData.networkConnected = mPendingData.networkConnected;
}

void DisplaySH1106::renderPower() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(POWER_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(POWER_REGION.y + mPixelShiftY);

    setLargeFont();
    mDisplay->setTextColor(SH1106_WHITE);

    char powerText[20];
    if (mPendingData.totalPower >= 10000) {
        snprintf(powerText, sizeof(powerText), "%.1f kW", mPendingData.totalPower / 1000.0f);
    } else if (mPendingData.totalPower > 0) {
        snprintf(powerText, sizeof(powerText), "%.0f W", mPendingData.totalPower);
    } else {
        snprintf(powerText, sizeof(powerText), STR_OFFLINE);
    }

    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(powerText, 0, 0, &x1, &y1, &w, &h);
    int16_t text_x = static_cast<int16_t>(x + (POWER_REGION.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(y + POWER_REGION.height - 5);

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(powerText);

    mCachedData.totalPower = mPendingData.totalPower;
}

void DisplaySH1106::renderDailyEnergy() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(DAILY_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(DAILY_REGION.y + mPixelShiftY);

    setSmallFont();
    mDisplay->setTextColor(SH1106_WHITE);
    mDisplay->setCursor(static_cast<int16_t>(x + 2), static_cast<int16_t>(y + 1));
    mDisplay->print(STR_TODAY);
    mDisplay->print(":");

    // Format value and unit separately
    char valueText[15];
    const char* unit;

    if (mPendingData.totalYieldDay >= 10000) {
        snprintf(valueText, sizeof(valueText), "%.1f", mPendingData.totalYieldDay / 1000.0f);
        unit = "kWh";
    } else {
        snprintf(valueText, sizeof(valueText), "%.0f", mPendingData.totalYieldDay);
        unit = "Wh";
    }

    // Get text bounds for centering value
    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(valueText, 0, 0, &x1, &y1, &w, &h);

    // Center the value in the region
    int16_t value_x = static_cast<int16_t>(x + (DAILY_REGION.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(y + 1);

    mDisplay->setCursor(value_x, text_y);
    mDisplay->print(valueText);

    // Right-align unit (smaller font if available)
    mDisplay->getTextBounds(unit, 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(x + DAILY_REGION.width - w - 2);

    mDisplay->setCursor(unit_x, text_y);
    mDisplay->print(unit);

    mCachedData.totalYieldDay = mPendingData.totalYieldDay;
}

void DisplaySH1106::renderTotalEnergy() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(TOTAL_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(TOTAL_REGION.y + mPixelShiftY);

    setSmallFont();
    mDisplay->setTextColor(SH1106_WHITE);
    mDisplay->setCursor(static_cast<int16_t>(x + 2), static_cast<int16_t>(y + 1));
    mDisplay->print(STR_TOTAL);
    mDisplay->print(":");

    // Format value and unit separately
    char valueText[15];
    const char* unit;

    if (mPendingData.totalYieldTotal >= 10000) {
        snprintf(valueText, sizeof(valueText), "%.2f", mPendingData.totalYieldTotal / 1000.0f);
        unit = "MWh";
    } else {
        snprintf(valueText, sizeof(valueText), "%.0f", mPendingData.totalYieldTotal);
        unit = "kWh";
    }

    // Get text bounds for centering value
    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(valueText, 0, 0, &x1, &y1, &w, &h);

    // Center the value in the region
    int16_t value_x = static_cast<int16_t>(x + (TOTAL_REGION.width - w) / 2);
    int16_t text_y = static_cast<int16_t>(y + 1);

    mDisplay->setCursor(value_x, text_y);
    mDisplay->print(valueText);

    // Right-align unit
    mDisplay->getTextBounds(unit, 0, 0, &x1, &y1, &w, &h);
    int16_t unit_x = static_cast<int16_t>(x + TOTAL_REGION.width - w - 2);

    mDisplay->setCursor(unit_x, text_y);
    mDisplay->print(unit);

    mCachedData.totalYieldTotal = mPendingData.totalYieldTotal;
}

void DisplaySH1106::renderStatus() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(STATUS_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(STATUS_REGION.y + mPixelShiftY);

    mDisplay->setFont();
    mDisplay->setTextColor(SH1106_WHITE);

    char statusText[20];
    if (mPendingData.isprod == 0) {
        if (mPendingData.deviceName.length() > 0) {
            snprintf(statusText, sizeof(statusText), "%s ", mPendingData.deviceName.c_str());
        } else {
            snprintf(statusText, sizeof(statusText), STR_OFFLINE);
        }
    } else {
        snprintf(statusText, sizeof(statusText), "%d Inverter %s", mPendingData.isprod, STR_ONLINE);
    }

    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(statusText, 0, 0, &x1, &y1, &w, &h);
    int16_t text_x = static_cast<int16_t>(x + (STATUS_REGION.width - w) / 2);

    mDisplay->setCursor(text_x, static_cast<int16_t>(y + 1));
    mDisplay->print(statusText);

    mCachedData.isprod = mPendingData.isprod;
}

void DisplaySH1106::renderWifiRSSI() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(WIFI_REGION.x + mPixelShiftX + 2);
    int16_t y = static_cast<int16_t>(WIFI_REGION.y + mPixelShiftY + 2);

    // WiFi Signal Bars (4 Balken)
    drawSignalBars(x, y, static_cast<int8_t>(mPendingData.wifiRSSI), true);

    mCachedData.wifiRSSI = mPendingData.wifiRSSI;
}

void DisplaySH1106::renderRadioRSSI() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(RADIO_REGION.x + mPixelShiftX + 3);
    int16_t y = static_cast<int16_t>(RADIO_REGION.y + mPixelShiftY + 2);

    // Radio/Pseudo RSSI Bars (4 Balken)
    drawSignalBars(x, y, mPendingData.radioQuality, false);

    mCachedData.radioQuality = mPendingData.radioQuality;
}

void DisplaySH1106::drawSignalBars(int16_t x, int16_t y, int8_t strength, bool isWifi) {
    if (!mDisplay) return;

    // HORIZONTALE Balken - zur Mitte wachsend
    const uint8_t barHeight = 4;     // Höhe jedes Balkens
    const uint8_t barSpacing = 1;    // Spacing
    const uint8_t numBars = 4;       // Anzahl der Balken
    const uint8_t maxWidth = 4;      // Maximale Breite
    const uint8_t maxHeight = numBars * (barHeight + barSpacing);

    uint8_t activeBars = 0;

    // Beide (WiFi und Radio) nutzen jetzt dBm-Werte
    if (strength > -50) activeBars = 4;
    else if (strength > -60) activeBars = 3;
    else if (strength > -70) activeBars = 2;
    else if (strength > -80) activeBars = 1;
    else activeBars = 0;

    // Balken von unten nach oben stapeln
    for (uint8_t i = 0; i < numBars; i++) {
        // Breite steigt: unterster = schmalster, oberster = breitester
        uint8_t barWidth = static_cast<uint8_t>(((i + 1) * maxWidth) / numBars);

        int16_t barX, barY;

        // Y-Position: von unten nach oben
        barY = static_cast<int16_t>(y + (maxHeight - (i + 1) * (barHeight + barSpacing)));

        if (isWifi) {
            // WiFi (links): Balken wachsen nach RECHTS (zur Mitte)
            barX = x;
        } else {
            // Radio (rechts): Balken wachsen nach LINKS (zur Mitte)
            barX = static_cast<int16_t>(x + (maxWidth - barWidth));
        }

        if (i < activeBars) {
            // Aktiver Balken - gefüllt
            mDisplay->fillRect(barX, barY, barWidth, barHeight, SH1106_WHITE);
        }
    }
}

void DisplaySH1106::resetDisplayConfiguration() {
    if (!mInterface) return;

    // Kritische Register für korrekte Orientierung
    mInterface->sendCommand(SH1106_Display::SH1106_SEGREMAP | 0x1);        // Segment remap (horizontal flip)
    mInterface->sendCommand(SH1106_Display::SH1106_COMSCANDEC);            // COM scan direction

    // Weitere wichtige Register
    mInterface->sendCommand(SH1106_Display::SH1106_NORMALDISPLAY);         // Normal display (nicht invertiert)
    mInterface->sendCommand(SH1106_Display::SH1106_DISPLAYALLON_RESUME);   // Resume from display all on

    // Kontrast bestätigen
    mInterface->sendCommand(SH1106_Display::SH1106_SETCONTRAST);
    mInterface->sendCommand(mContrast);

    // Memory mode bestätigen (SH1106 verwendet Page Addressing)
    mInterface->sendCommand(SH1106_Display::SH1106_MEMORYMODE);
    mInterface->sendCommand(0x02); // Page addressing mode für SH1106

    // Rotation berücksichtigen
    if (mRotation == 2) {
        mInterface->sendCommand(SH1106_Display::SH1106_SEGREMAP | 0x0);    // Umkehrung für 180° Rotation
        mInterface->sendCommand(SH1106_Display::SH1106_COMSCANINC);        // COM scan direction umkehren
    }
}

//-----------------------------------------------------------------------------
// Helper Functions
//-----------------------------------------------------------------------------
bool DisplaySH1106::checkForChanges() {
    bool hasChanges = false;

    memset(&mUpdateFlags, 0, sizeof(mUpdateFlags));

    bool forceComplete = (mCachedData.totalPower < 0) ||
                        (mCachedData.ip.length() == 0) ||
                        (mCachedData.isprod == 255);

    if (forceComplete) {
        mUpdateFlags.complete = true;
        hasChanges = true;
    }

    if (hasValueChanged(mPendingData.totalPower, mCachedData.totalPower, 1.0f)) {
        mUpdateFlags.power = true;
        hasChanges = true;
    }

    if (hasValueChanged(mPendingData.totalYieldDay, mCachedData.totalYieldDay, 1.0f)) {
        mUpdateFlags.daily = true;
        hasChanges = true;
    }

    if (hasValueChanged(mPendingData.totalYieldTotal, mCachedData.totalYieldTotal, 1.0f)) {
        mUpdateFlags.total = true;
        hasChanges = true;
    }

    if (mPendingData.isprod != mCachedData.isprod) {
        mUpdateFlags.status = true;
        hasChanges = true;
    }

    if (hasStringChanged(mPendingData.ip, mCachedData.ip) ||
        (mPendingData.networkConnected != mCachedData.networkConnected)) {
        mUpdateFlags.header = true;
        hasChanges = true;
    }

    if (abs(mPendingData.wifiRSSI - mCachedData.wifiRSSI) >= 1) {
        mUpdateFlags.wifi = true;
        hasChanges = true;
    }

    if (mPendingData.radioQuality != mCachedData.radioQuality) {
        mUpdateFlags.radio = true;
        hasChanges = true;
    }

    return hasChanges;
}

void DisplaySH1106::calculatePixelShift() {
    uint32_t currentTime = millis();
    if (currentTime - mLastPixelShiftTime > PIXEL_SHIFT_INTERVAL_MS) {

#ifdef ESP32
        if (mDisplayMutex && xSemaphoreTake(mDisplayMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
#endif
            int8_t oldShiftX = mPixelShiftX;
            int8_t oldShiftY = mPixelShiftY;

            // *** 1. Async-Update stoppen ***
            mUpdateRequested.store(false);
            mAsyncStep.store(AsyncUpdateStep::IDLE);
            vTaskDelay(pdMS_TO_TICKS(50));  // Warten bis processAsyncUpdate beendet

            // *** 2. Pixel-Shift berechnen ***
            int32_t shiftPattern = (currentTime / PIXEL_SHIFT_INTERVAL_MS) % 9;
            switch (shiftPattern) {
                case 0: mPixelShiftX = 0; mPixelShiftY = 0; break;
                case 1: mPixelShiftX = 1; mPixelShiftY = 0; break;
                case 2: mPixelShiftX = 1; mPixelShiftY = 1; break;
                case 3: mPixelShiftX = 0; mPixelShiftY = 1; break;
                case 4: mPixelShiftX = -1; mPixelShiftY = 1; break;
                case 5: mPixelShiftX = -1; mPixelShiftY = 0; break;
                case 6: mPixelShiftX = -1; mPixelShiftY = -1; break;
                case 7: mPixelShiftX = 0; mPixelShiftY = -1; break;
                case 8: mPixelShiftX = 1; mPixelShiftY = -1; break;
            }

            mPixelShiftX = constrain(mPixelShiftX, -PIXEL_SHIFT_RANGE, PIXEL_SHIFT_RANGE);
            mPixelShiftY = constrain(mPixelShiftY, -PIXEL_SHIFT_RANGE, PIXEL_SHIFT_RANGE);

            if (oldShiftX != mPixelShiftX || oldShiftY != mPixelShiftY) {
                // *** 3. Buffer clearen ***
                mDisplay->clearBuffer();

                // *** 4. Cache invalidieren ***
                mCachedData.totalPower = -1;
                mCachedData.ip = "";
                mCachedData.isprod = 255;

                // *** 5. Kompletten Redraw starten ***
                mUpdateFlags.complete = true;
                mUpdateRequested.store(true);

                mLastPixelShiftTime = currentTime;

                #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
                Log.info(DebugPrint::Function::Display, "SH1106: PixelShift (%d,%d) -> Clean redraw",
                         mPixelShiftX, mPixelShiftY);
                #endif
            }

#ifdef ESP32
            xSemaphoreGive(mDisplayMutex);
        }
#endif
    }
}

void DisplaySH1106::clearRegion(const DisplayRegion& region) {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(region.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(region.y + mPixelShiftY);

    mDisplay->fillRect(x, y, region.width, region.height, SH1106_BLACK);
}

bool DisplaySH1106::hasValueChanged(float newValue, float& cachedValue, float threshold) {
    if (cachedValue < 0) {
        cachedValue = newValue;
        return true;
    }

    if (fabs(newValue - cachedValue) >= threshold) {
        return true;
    }

    return false;
}

bool DisplaySH1106::hasStringChanged(const String& newValue, String& cachedValue) {
    if (cachedValue.length() == 0) {
        cachedValue = newValue;
        return true;
    }

    if (newValue != cachedValue) {
        return true;
    }

    return false;
}

void DisplaySH1106::resetAsyncState() {
    mUpdateRequested.store(false);
    mAsyncStep.store(AsyncUpdateStep::IDLE);
    memset(&mUpdateFlags, 0, sizeof(mUpdateFlags));
}

bool DisplaySH1106::motionSensorActive() {
    if (mPirPin < 0) {
        return true;
    }

#ifdef ESP8266
    if (mPirPin == A0) {
        return (analogRead(A0) >= 512);
    }
#endif

    return digitalRead(mPirPin) == HIGH;
}

void DisplaySH1106::updateDisplayPower() {
    uint32_t currentTime = millis();
    // WR offline logic using mPendingData.isprod
    if (mPowerSaveEnabled) {
        if (mPendingData.isprod > 0) {
            mLastOnlineTime = currentTime;
        } else {
            if (currentTime - mLastOnlineTime > DISPLAY_TIMEOUT_MS) {
                if (mDisplayActive) {
                    mDisplayActive = false;
                    if (mDisplay) mDisplay->setPowerSave(true);
                }
                return;
            }
        }
    }

    bool motionDetected = motionSensorActive();
    if (motionDetected) {
        mLastMotionTime = currentTime;

        if (!mDisplayActive) {
            mDisplayActive = true;
            if (mDisplay) {
                mDisplay->setPowerSave(false);
            }
            mUpdateFlags.complete = true;
            mUpdateRequested.store(true);
        }
    } else {
        if (mDisplayActive &&
            (currentTime - mLastMotionTime > DISPLAY_TIMEOUT_MS)) {

            mDisplayActive = false;
            if (mDisplay) {
                mDisplay->setPowerSave(true);
            }
        }
    }
}

void DisplaySH1106::setSmallFont() {
    if (mDisplay) {
        mDisplay->setFont(nullptr);
        mDisplay->setTextSize(1);
    }
}

void DisplaySH1106::setMediumFont() {
    if (mDisplay) {
        mDisplay->setFont(nullptr);
        mDisplay->setTextSize(2);
    }
}

void DisplaySH1106::setLargeFont() {
    if (mDisplay) {
        mDisplay->setFont(&FreeSans12pt7b);
    }
}

//-----------------------------------------------------------------------------
// Performance Statistics (Debug)
//-----------------------------------------------------------------------------
#ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
void DisplaySH1106::printPerformanceStats() const {
    static uint32_t lastStatsTime = 0;
    static uint32_t updateCount = 0;
    static uint32_t totalUpdateTime = 0;

    uint32_t currentTime = millis();

    updateCount++;

    // Print stats every 60 seconds
    if (currentTime - lastStatsTime > 60000) {
        float avgUpdateTime = updateCount > 0 ? (float)totalUpdateTime / updateCount : 0;
        float updatesPerMin = updateCount;

        Log.info(DebugPrint::Function::Display, "SH1106: Updates/min: %.1f | Avg time: %.1fms | Active: %s",
                 updatesPerMin, avgUpdateTime, mDisplayActive ? "YES" : "NO");

        Log.info(DebugPrint::Function::Display, "SH1106: PixelShift: %d,%d | Motion Pin: %d | PowerSave: %s",
                 mPixelShiftX, mPixelShiftY, mPirPin, mPowerSaveEnabled ? "ON" : "OFF");

        // Reset counters
        lastStatsTime = currentTime;
        updateCount = 0;
        totalUpdateTime = 0;
    }
}
#endif

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SH1106_128X64*/

#endif /*ENABLE_PLUGIN_DISPLAY*/
