//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_DISPLAY)

#if defined(ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64) || defined(ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64)

//-----------------------------------------------------------------------------
// Ahoy DTU - SSD1309 OLED Display Implementation
// Thread-safe, Non-blocking, Adafruit GFX based
//-----------------------------------------------------------------------------

#include "plugins/display/Display_SSD1309.h"
#include "plugins/display/imagedata.h"
#include "utils/helper.h"
#include "version.h"
#include "plugins/plugin_lang.h"

// Include Adafruit GFX Fonts
#include <Fonts/FreeSans12pt7b.h>

//-----------------------------------------------------------------------------
// Display Region Definitions (optimized for 128x64)
//-----------------------------------------------------------------------------
const DisplaySSD1309::DisplayRegion DisplaySSD1309::HEADER_REGION = {0, 0, 128, 10};
const DisplaySSD1309::DisplayRegion DisplaySSD1309::POWER_REGION = {10, 10, 108, 24};
const DisplaySSD1309::DisplayRegion DisplaySSD1309::WIFI_REGION = {0, 10, 10, 24};
const DisplaySSD1309::DisplayRegion DisplaySSD1309::RADIO_REGION = {118, 10, 10, 24};
const DisplaySSD1309::DisplayRegion DisplaySSD1309::DAILY_REGION = {0, 34, 128, 10};
const DisplaySSD1309::DisplayRegion DisplaySSD1309::TOTAL_REGION = {0, 44, 128, 10};
const DisplaySSD1309::DisplayRegion DisplaySSD1309::STATUS_REGION = {0, 54, 128, 10};

//-----------------------------------------------------------------------------
// I2C Interface Implementation
//-----------------------------------------------------------------------------
SSD1309_I2C::SSD1309_I2C(uint8_t addr, TwoWire* wire)
    : mI2CAddr(addr), mWire(wire) {
}

bool SSD1309_I2C::begin() {
    mWire->begin();
    return true;
}

void SSD1309_I2C::sendCommand(uint8_t cmd) {
    mWire->beginTransmission(mI2CAddr);
    mWire->write(SSD1309_I2C_CMD);
    mWire->write(cmd);
    mWire->endTransmission();
}

void SSD1309_I2C::sendData(const uint8_t* data, size_t len) {
    // Send in chunks to avoid I2C buffer overflow
    constexpr size_t CHUNK_SIZE = 16;

    for (size_t i = 0; i < len; i += CHUNK_SIZE) {
        size_t chunk = (len - i > CHUNK_SIZE) ? CHUNK_SIZE : (len - i);

        mWire->beginTransmission(mI2CAddr);
        mWire->write(SSD1309_I2C_DATA);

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

void SSD1309_I2C::end() {
    // Nothing to do for I2C
}

#ifdef ESP32
//-----------------------------------------------------------------------------
// SPI Interface Implementation (ESP32 only)
//-----------------------------------------------------------------------------
SSD1309_SPI::SSD1309_SPI(int8_t cs, int8_t dc, int8_t rst, SPIClass* spi)
    : mCS(cs), mDC(dc), mRST(rst), mSPI(spi), mSPISettings(8000000, MSBFIRST, SPI_MODE0) {
}

bool SSD1309_SPI::begin() {
    if (mCS >= 0) pinMode(mCS, OUTPUT);
    if (mDC >= 0) pinMode(mDC, OUTPUT);
    if (mRST >= 0) pinMode(mRST, OUTPUT);

    // Reset display
    reset();
    return true;
}

void SSD1309_SPI::reset() {
    if (mRST >= 0) {
        digitalWrite(mRST, HIGH);
        delay(1);
        digitalWrite(mRST, LOW);
        delay(10);
        digitalWrite(mRST, HIGH);
        delay(10);
    }
}

void SSD1309_SPI::sendCommand(uint8_t cmd) {
    if (mDC >= 0) digitalWrite(mDC, LOW);  // Command mode
    if (mCS >= 0) digitalWrite(mCS, LOW);

    mSPI->beginTransaction(mSPISettings);
    mSPI->transfer(cmd);
    mSPI->endTransaction();

    if (mCS >= 0) digitalWrite(mCS, HIGH);
}

void SSD1309_SPI::sendData(const uint8_t* data, size_t len) {
    if (mDC >= 0) digitalWrite(mDC, HIGH); // Data mode
    if (mCS >= 0) digitalWrite(mCS, LOW);

    mSPI->beginTransaction(mSPISettings);

    // Send in chunks with yield points
    constexpr size_t CHUNK_SIZE = 64;
    for (size_t i = 0; i < len; i += CHUNK_SIZE) {
        size_t chunk = (len - i > CHUNK_SIZE) ? CHUNK_SIZE : (len - i);
        mSPI->transferBytes(const_cast<uint8_t*>(&data[i]), nullptr, chunk);

        // Yield for other tasks in long transfers
        if (i + CHUNK_SIZE < len) {
            vTaskDelay(1);
        }
    }

    mSPI->endTransaction();
    if (mCS >= 0) digitalWrite(mCS, HIGH);
}

void SSD1309_SPI::end() {
    mSPI->end();
}
#endif

//-----------------------------------------------------------------------------
// SSD1309 Display Driver Implementation
//-----------------------------------------------------------------------------
SSD1309_Display::SSD1309_Display(SSD1309_Interface* interface)
    : Adafruit_GFX(SSD1309_DISPLAY_WIDTH, SSD1309_DISPLAY_HEIGHT)
    , mInterface(interface)
    , mBuffer(nullptr) {

    mBuffer = static_cast<uint8_t*>(malloc(SSD1309_BUFFER_SIZE));
    if (mBuffer) {
        clearBuffer();
    }
}

SSD1309_Display::~SSD1309_Display() {
    if (mBuffer) {
        free(mBuffer);
        mBuffer = nullptr;
    }
}

bool SSD1309_Display::begin() {
    if (!mInterface || !mBuffer) {
        return false;
    }

    if (!mInterface->begin()) {
        return false;
    }

    // SSD1309 Initialization sequence
    mInterface->sendCommand(SSD1309_DISPLAYOFF);

    mInterface->sendCommand(SSD1309_SETDISPLAYCLOCKDIV);
    mInterface->sendCommand(0x80);

    mInterface->sendCommand(SSD1309_SETMULTIPLEX);
    mInterface->sendCommand(SSD1309_DISPLAY_HEIGHT - 1);

    mInterface->sendCommand(SSD1309_SETDISPLAYOFFSET);
    mInterface->sendCommand(0x0);

    mInterface->sendCommand(SSD1309_SETSTARTLINE | 0x0);

    mInterface->sendCommand(SSD1309_CHARGEPUMP);
    mInterface->sendCommand(0x14);

    mInterface->sendCommand(SSD1309_MEMORYMODE);
    mInterface->sendCommand(0x00);

    mInterface->sendCommand(SSD1309_SEGREMAP | 0x1);
    mInterface->sendCommand(SSD1309_COMSCANDEC);

    mInterface->sendCommand(SSD1309_SETCOMPINS);
    mInterface->sendCommand(0x12);

    mInterface->sendCommand(SSD1309_SETCONTRAST);
    mInterface->sendCommand(0x80);

    mInterface->sendCommand(SSD1309_SETPRECHARGE);
    mInterface->sendCommand(0x22);

    mInterface->sendCommand(SSD1309_SETVCOMDETECT);
    mInterface->sendCommand(0x40);

    mInterface->sendCommand(SSD1309_DISPLAYALLON_RESUME);
    mInterface->sendCommand(SSD1309_NORMALDISPLAY);

    mInterface->sendCommand(SSD1309_DISPLAYON);

    return true;
}

void SSD1309_Display::display() {
    if (!mInterface || !mBuffer) return;

    mInterface->sendCommand(SSD1309_COLUMNADDR);
    mInterface->sendCommand(0);
    mInterface->sendCommand(SSD1309_DISPLAY_WIDTH - 1);

    mInterface->sendCommand(SSD1309_PAGEADDR);
    mInterface->sendCommand(0);
    mInterface->sendCommand((SSD1309_DISPLAY_HEIGHT / 8) - 1);

    mInterface->sendData(mBuffer, SSD1309_BUFFER_SIZE);
}

void SSD1309_Display::clearDisplay() {
    clearBuffer();
    display();
}

void SSD1309_Display::clearBuffer() {
    if (mBuffer) {
        memset(mBuffer, 0, SSD1309_BUFFER_SIZE);
    }
}

void SSD1309_Display::drawPixel(int16_t x, int16_t y, uint16_t color) {
    // Strikte Bounds-Checks VOR Buffer-Zugriff
    if (!mBuffer || x < 0 || y < 0 || x >= width() || y >= height()) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        if (x < 0 || y < 0 || x >= width() || y >= height()) {
            Log.info(DebugPrint::Function::Display, "SSD1309: Pixel out of bounds: (%d,%d)", x, y);
        }
        #endif
        return;
    }

    switch (getRotation() & 0x3) {
        case 2:
            x = SSD1309_DISPLAY_WIDTH - x - 1;
            y = SSD1309_DISPLAY_HEIGHT - y - 1;
            break;
        default:
            break;
    }

    uint16_t index = static_cast<uint16_t>(x + (y / 8) * SSD1309_DISPLAY_WIDTH);

    // Index-Bounds-Check
    if (index >= SSD1309_BUFFER_SIZE) {
        #ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
        Log.info(DebugPrint::Function::Display, "SSD1309: Buffer index overflow: %d >= %d", index, SSD1309_BUFFER_SIZE);
        #endif
        return;
    }

    uint8_t bit = static_cast<uint8_t>(1 << (y & 7));

    if (color == SSD1309_WHITE) {
        mBuffer[index] |= bit;
    } else {
        mBuffer[index] &= static_cast<uint8_t>(~bit);
    }
}

bool SSD1309_Display::getPixel(int16_t x, int16_t y) const {
    if (!mBuffer || x < 0 || y < 0 || x >= width() || y >= height()) {
        return false;
    }

    switch (getRotation() & 0x3) {
        case 2:
            x = SSD1309_DISPLAY_WIDTH - x - 1;
            y = SSD1309_DISPLAY_HEIGHT - y - 1;
            break;
        default:
            break;
    }

    uint16_t index = static_cast<uint16_t>(x + (y / 8) * SSD1309_DISPLAY_WIDTH);
    uint8_t bit = static_cast<uint8_t>(1 << (y & 7));

    return (mBuffer[index] & bit) != 0;
}

void SSD1309_Display::setContrast(uint8_t contrast) {
    if (mInterface) {
        mInterface->sendCommand(SSD1309_SETCONTRAST);
        mInterface->sendCommand(contrast);
    }
}

void SSD1309_Display::setPowerSave(bool enable) {
    if (mInterface) {
        mInterface->sendCommand(enable ? SSD1309_DISPLAYOFF : SSD1309_DISPLAYON);
    }
}

void SSD1309_Display::setDisplayOn(bool on) {
    setPowerSave(!on);
}

//-----------------------------------------------------------------------------
// Main Display Controller Implementation
//-----------------------------------------------------------------------------
DisplaySSD1309::DisplaySSD1309()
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

DisplaySSD1309::~DisplaySSD1309() {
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

void DisplaySSD1309::init(uint8_t displayType, int8_t pin1, int8_t pin2, int8_t pin3, int8_t pin4, int8_t pin5) {
    if (mInterface) {
        delete mInterface;
        mInterface = nullptr;
    }

    if (mDisplay) {
        delete mDisplay;
        mDisplay = nullptr;
    }

    if (displayType == DISP_TYPE_T7_SSD1309_128X64) {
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

        mInterface = new SSD1309_I2C(i2cAddr, &Wire);

    } else if (displayType == DISP_TYPE_T8_SSD1309_128X64) {
#ifdef ESP32

        // SPI Mode: pin1=CS, pin2=DC, pin3=RST, pin4=CLK, pin5=MOSI
        if (pin1 < 0 || pin2 < 0) {
            return;
        }

        // Display hat eigene SPI-Pins - separaten Bus initialisieren
        static SPIClass* displaySPI = nullptr;
        if (!displaySPI) {
            displaySPI = new SPIClass(HSPI);  // Zweiter Hardware-SPI-Bus
        }

        if (pin4 >= 0 && pin5 >= 0) {
            // SCK, MISO, MOSI, CS
            displaySPI->begin(pin4, -1, pin5, pin1);
        }

        mInterface = new SSD1309_SPI(pin1, pin2, pin3, displaySPI);
#else
        return; // SPI not supported on ESP8266
#endif
    } else {
        return;
    }

    mDisplay = new SSD1309_Display(mInterface);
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
        "ssd1309_display",
        TASK_STACK_SIZE,
        this,
        TASK_PRIORITY,
        &mTaskHandle,
        TASK_CORE
    );
#endif
}

#ifdef ESP32
void DisplaySSD1309::displayTaskWrapper(void* parameter) {
    static_cast<DisplaySSD1309*>(parameter)->displayTask();
}

void DisplaySSD1309::displayTask() {
    TickType_t lastWakeTime = xTaskGetTickCount();

    while (true) {
        bool motionDetected = motionSensorActive();
        loop(motionDetected);

        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
    }
}
#endif

void DisplaySSD1309::config(uint8_t rotation, bool enPowerSave, bool enablePixelShift, uint8_t contrast) {
    mRotation = rotation;
    mPowerSaveEnabled = enPowerSave;
    mPixelShiftEnabled = enablePixelShift;
    mContrast = contrast;

    if (mDisplay) {
        mDisplay->setRotation(mRotation);
        mDisplay->setContrast(mContrast);
    }
}

void DisplaySSD1309::setMotionSensor(int8_t pirPin) {
    mPirPin = pirPin;
    if (mPirPin >= 0) {
        pinMode(mPirPin, INPUT);
    }
}

void DisplaySSD1309::setApp(IApp* app) {
    mApp = app;
}

void DisplaySSD1309::requestAsyncUpdate(float totalPower, float totalYieldDay, float totalYieldTotal,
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

bool DisplaySSD1309::loop(bool motionDetected) {
    if (!mDisplay) return false;

    updateDisplayPower();

    if (mPixelShiftEnabled) {
        calculatePixelShift();
    }

    processAsyncUpdate();

    return true;
}

void DisplaySSD1309::processAsyncUpdate() {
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

bool DisplaySSD1309::isAsyncUpdateActive() const {
    return mAsyncStep.load() != AsyncUpdateStep::IDLE;
}

//-----------------------------------------------------------------------------
// Render Functions
//-----------------------------------------------------------------------------
void DisplaySSD1309::renderBootScreen() {
    if (!mDisplay) return;

    mDisplay->clearBuffer();

    mDisplay->drawBitmap(64, 0, logo_64x64, 64, 64, SSD1309_WHITE);

    setSmallFont();
    mDisplay->setTextColor(SSD1309_WHITE);

    const char* bootText = "Ahoy DTU";
    int16_t x1, y1;
    uint16_t w, h;
    mDisplay->getTextBounds(bootText, 0, 0, &x1, &y1, &w, &h);
    int16_t text_x = static_cast<int16_t>((SSD1309_DISPLAY_WIDTH - 64 - w) / 2);
    int16_t text_y = (SSD1309_DISPLAY_HEIGHT / 2) - 25;

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(bootText);

    const char* urlText = "ahoydtu.de";
    mDisplay->getTextBounds(urlText, 0, 0, &x1, &y1, &w, &h);
    text_x = static_cast<int16_t>((SSD1309_DISPLAY_WIDTH - 64 - w) / 2);
    text_y = (SSD1309_DISPLAY_HEIGHT / 2) - 3;

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(urlText);

    const char* versionText = VERSION_STRING;
    mDisplay->getTextBounds(versionText, 0, 0, &x1, &y1, &w, &h);
    text_x = static_cast<int16_t>((SSD1309_DISPLAY_WIDTH - 64 - w) / 2);
    text_y = (SSD1309_DISPLAY_HEIGHT / 2) + 19;

    mDisplay->setCursor(text_x, text_y);
    mDisplay->print(versionText);

    mDisplay->display();
}

void DisplaySSD1309::renderHeader() {
    if (!mDisplay) return;

    clearRegion(HEADER_REGION);

    int16_t x = static_cast<int16_t>(HEADER_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(HEADER_REGION.y + mPixelShiftY);

    setSmallFont();
    mDisplay->setTextColor(SSD1309_WHITE);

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

void DisplaySSD1309::renderPower() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(POWER_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(POWER_REGION.y + mPixelShiftY);

    setLargeFont();
    mDisplay->setTextColor(SSD1309_WHITE);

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

void DisplaySSD1309::renderDailyEnergy() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(DAILY_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(DAILY_REGION.y + mPixelShiftY);

    setSmallFont();
    mDisplay->setTextColor(SSD1309_WHITE);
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

void DisplaySSD1309::renderTotalEnergy() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(TOTAL_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(TOTAL_REGION.y + mPixelShiftY);

    setSmallFont();
    mDisplay->setTextColor(SSD1309_WHITE);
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

void DisplaySSD1309::renderStatus() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(STATUS_REGION.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(STATUS_REGION.y + mPixelShiftY);

    mDisplay->setFont();
    mDisplay->setTextColor(SSD1309_WHITE);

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

void DisplaySSD1309::renderWifiRSSI() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(WIFI_REGION.x + mPixelShiftX + 2);
    int16_t y = static_cast<int16_t>(WIFI_REGION.y + mPixelShiftY + 2);

    // WiFi Signal Bars (4 Balken)
    drawSignalBars(x, y, static_cast<int8_t>(mPendingData.wifiRSSI), true);

    mCachedData.wifiRSSI = mPendingData.wifiRSSI;
}

void DisplaySSD1309::renderRadioRSSI() {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(RADIO_REGION.x + mPixelShiftX + 3);
    int16_t y = static_cast<int16_t>(RADIO_REGION.y + mPixelShiftY + 2);

    // Radio/Pseudo RSSI Bars (4 Balken)
    drawSignalBars(x, y, mPendingData.radioQuality, false);

    mCachedData.radioQuality = mPendingData.radioQuality;
}

void DisplaySSD1309::drawSignalBars(int16_t x, int16_t y, int8_t strength, bool isWifi) {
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
            mDisplay->fillRect(barX, barY, barWidth, barHeight, SSD1309_WHITE);
        }
    }
}

void DisplaySSD1309::resetDisplayConfiguration() {
    if (!mInterface) return;

    // Kritische Register für korrekte Orientierung
    mInterface->sendCommand(SSD1309_Display::SSD1309_SEGREMAP | 0x1);        // Segment remap (horizontal flip)
    mInterface->sendCommand(SSD1309_Display::SSD1309_COMSCANDEC);            // COM scan direction

    // Weitere wichtige Register
    mInterface->sendCommand(SSD1309_Display::SSD1309_NORMALDISPLAY);         // Normal display (nicht invertiert)
    mInterface->sendCommand(SSD1309_Display::SSD1309_DISPLAYALLON_RESUME);   // Resume from display all on

    // Kontrast bestätigen
    mInterface->sendCommand(SSD1309_Display::SSD1309_SETCONTRAST);
    mInterface->sendCommand(mContrast);

    // Memory mode bestätigen
    mInterface->sendCommand(SSD1309_Display::SSD1309_MEMORYMODE);
    mInterface->sendCommand(0x00); // Horizontal addressing mode

    // Rotation berücksichtigen
    if (mRotation == 2) {
        mInterface->sendCommand(SSD1309_Display::SSD1309_SEGREMAP | 0x0);    // Umkehrung für 180° Rotation
        mInterface->sendCommand(SSD1309_Display::SSD1309_COMSCANINC);        // COM scan direction umkehren
    }
}

//-----------------------------------------------------------------------------
// Helper Functions
//-----------------------------------------------------------------------------
bool DisplaySSD1309::checkForChanges() {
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

void DisplaySSD1309::calculatePixelShift() {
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
                Log.info(DebugPrint::Function::Display, "SSD1309: PixelShift (%d,%d) -> Clean redraw",
                         mPixelShiftX, mPixelShiftY);
                #endif
            }

#ifdef ESP32
            xSemaphoreGive(mDisplayMutex);
        }
#endif
    }
}

void DisplaySSD1309::clearRegion(const DisplayRegion& region) {
    if (!mDisplay) return;

    int16_t x = static_cast<int16_t>(region.x + mPixelShiftX);
    int16_t y = static_cast<int16_t>(region.y + mPixelShiftY);

    mDisplay->fillRect(x, y, region.width, region.height, SSD1309_BLACK);
}

bool DisplaySSD1309::hasValueChanged(float newValue, float& cachedValue, float threshold) {
    if (cachedValue < 0) {
        cachedValue = newValue;
        return true;
    }

    if (fabs(newValue - cachedValue) >= threshold) {
        return true;
    }

    return false;
}

bool DisplaySSD1309::hasStringChanged(const String& newValue, String& cachedValue) {
    if (cachedValue.length() == 0) {
        cachedValue = newValue;
        return true;
    }

    if (newValue != cachedValue) {
        return true;
    }

    return false;
}

void DisplaySSD1309::resetAsyncState() {
    mUpdateRequested.store(false);
    mAsyncStep.store(AsyncUpdateStep::IDLE);
    memset(&mUpdateFlags, 0, sizeof(mUpdateFlags));
}

bool DisplaySSD1309::motionSensorActive() {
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

void DisplaySSD1309::updateDisplayPower() {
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

void DisplaySSD1309::setSmallFont() {
    if (mDisplay) {
        mDisplay->setFont(nullptr);
        mDisplay->setTextSize(1);
    }
}

void DisplaySSD1309::setLargeFont() {
    if (mDisplay) {
        mDisplay->setFont(&FreeSans12pt7b);
    }
}

//-----------------------------------------------------------------------------
// Performance Statistics (Debug)
//-----------------------------------------------------------------------------
#ifdef ENABLE_PLUGIN_DISPLAY_DEBUG
void DisplaySSD1309::printPerformanceStats() const {
    static uint32_t lastStatsTime = 0;
    static uint32_t updateCount = 0;
    static uint32_t totalUpdateTime = 0;

    uint32_t currentTime = millis();

    updateCount++;

    // Print stats every 60 seconds
    if (currentTime - lastStatsTime > 60000) {
        float avgUpdateTime = updateCount > 0 ? (float)totalUpdateTime / updateCount : 0;
        float updatesPerMin = updateCount;

        Log.info(DebugPrint::Function::Display, "SSD1309: Updates/min: %.1f | Avg time: %.1fms | Active: %s",
                 updatesPerMin, avgUpdateTime, mDisplayActive ? "YES" : "NO");

        Log.info(DebugPrint::Function::Display, "SSD1309: PixelShift: %d,%d | Motion Pin: %d | PowerSave: %s",
                 mPixelShiftX, mPixelShiftY, mPirPin, mPowerSaveEnabled ? "ON" : "OFF");

        // Reset counters
        lastStatsTime = currentTime;
        updateCount = 0;
        totalUpdateTime = 0;
    }
}
#endif

#endif /*ENABLE_PLUGIN_DISPLAY_TYPE_I2C_SSD1309_128X64 || ENABLE_PLUGIN_DISPLAY_TYPE_SPI_SSD1309_128X64*/

#endif /*ENABLE_PLUGIN_DISPLAY*/
