//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SPIPATCHER_HPP__
    #define __SPIPATCHER_HPP__

    #include "utils/SpiPatcherHandle.h"

    #include <driver/spi_master.h>
    #include <freertos/semphr.h>
    #include "utils/DebugPrint.hpp"

    #if (SOC_SPI_PERIPH_NUM > 2)
        #define SPI_HOST_OTHER SPI3_HOST
    #else
        #define SPI_HOST_OTHER SPI2_HOST
    #endif

class SpiPatcher {
    public:
        enum class Device : uint8_t { Nrf24 = 0x01, Cmt2300a = 0x02, W5500 = 0x04, Epaper = 0x08, Oled = 0x10 };

    protected:
        explicit SpiPatcher(spi_host_device_t dev)
            : mCurHandle(nullptr)
            , mutex {}
            , mutex_buffer {}
            , mHost2Cnt {0}
            , mHost3Cnt {0}
            , mDev {SPI2_HOST}
            , mBusState {ESP_FAIL}
            , mBusConfig {}
            , mDevices {0} {
            // Use binary semaphore instead of mutex for performance reasons
            mutex = xSemaphoreCreateBinaryStatic(&mutex_buffer);
            xSemaphoreGive(mutex);
            mDev      = dev;
            mBusState = ESP_FAIL;
        }

    public:
        SpiPatcher(const SpiPatcher& other) = delete;
        void operator=(const SpiPatcher&)   = delete;

        esp_err_t initBus(int mosi = -1, int miso = -1, int sclk = -1, spi_common_dma_t dmaType = SPI_DMA_DISABLED) {
            mBusConfig = spi_bus_config_t {.mosi_io_num     = mosi,
                                           .miso_io_num     = miso,
                                           .sclk_io_num     = sclk,
                                           .quadwp_io_num   = -1,
                                           .quadhd_io_num   = -1,
                                           .data4_io_num    = -1,
                                           .data5_io_num    = -1,
                                           .data6_io_num    = -1,
                                           .data7_io_num    = -1,
                                           .max_transfer_sz = SOC_SPI_MAXIMUM_BUFFER_SIZE,
                                           .flags           = 0,
                                           .intr_flags      = 0};
            ESP_ERROR_CHECK((mBusState = spi_bus_initialize(mDev, &mBusConfig, dmaType)));

            return mBusState;
        }

        static SpiPatcher* getInstance(spi_host_device_t dev, bool initialize = true) {
            if (SPI2_HOST == dev) {
                if (nullptr == InstanceHost2) {
                    InstanceHost2 = new SpiPatcher(dev);
                    if (initialize)
                        InstanceHost2->initBus();
                }
                return InstanceHost2;
            } else { // SPI3_HOST
                if (nullptr == InstanceHost3) {
                    InstanceHost3 = new SpiPatcher(dev);
                    if (initialize)
                        InstanceHost3->initBus();
                }
                return InstanceHost3;
            }
        }

        ~SpiPatcher() { vSemaphoreDelete(mutex); }

        inline void registerDevice(Device device) { mDevices |= static_cast<uint8_t>(device); }

        inline void unregisterDevice(Device device) { mDevices &= ~static_cast<uint8_t>(device); }

        static uint8_t registeredDevices(spi_host_device_t dev) {
            if (SPI2_HOST == dev)
                return (nullptr != InstanceHost2) ? InstanceHost2->mDevices : 0;
    #if (SOC_SPI_PERIPH_NUM > 2)
            if (SPI3_HOST == dev)
                return (nullptr != InstanceHost3) ? InstanceHost3->mDevices : 0;
    #endif
            return 0;
        }

        inline void addDevice(spi_host_device_t host_id, const spi_device_interface_config_t* dev_config,
                              spi_device_handle_t* handle) {
            assert(mBusState == ESP_OK);
            if (SPI2_HOST == host_id)
                mHost2Cnt++;
    #if (SOC_SPI_PERIPH_NUM > 2)
            if (SPI3_HOST == host_id)
                mHost3Cnt++;
    #endif

            if ((mHost2Cnt > 3) || (mHost3Cnt > 3)) {
                Log.error(DebugPrint::Function::System, "maximum number of SPI devices reached (3)");
            }

            ESP_ERROR_CHECK(spi_bus_add_device(host_id, dev_config, handle));
        }

        inline void request(SpiPatcherHandle* handle) {
            assert(mBusState == ESP_OK);
            xSemaphoreTake(mutex, portMAX_DELAY);

            if (mCurHandle != handle) {
                if (mCurHandle) {
                    mCurHandle->unpatch();
                }
                mCurHandle = handle;
                if (mCurHandle) {
                    mCurHandle->patch();
                }
            }
        }

        inline void release() {
            assert(mBusState == ESP_OK);
            xSemaphoreGive(mutex);
        }

        inline void detach(SpiPatcherHandle* handle) {
            assert(mBusState == ESP_OK);
            xSemaphoreTake(mutex, portMAX_DELAY);

            if (mCurHandle == handle) {
                mCurHandle->unpatch();
                mCurHandle = nullptr;
            }

            xSemaphoreGive(mutex);
        }

        inline void removeDevice(spi_host_device_t host_id, spi_device_handle_t handle) {
            if (nullptr == handle)
                return;

            assert(mBusState == ESP_OK);
            xSemaphoreTake(mutex, portMAX_DELAY);

            ESP_ERROR_CHECK(spi_bus_remove_device(handle));
            if ((SPI2_HOST == host_id) && (mHost2Cnt > 0))
                --mHost2Cnt;
    #if (SOC_SPI_PERIPH_NUM > 2)
            if ((SPI3_HOST == host_id) && (mHost3Cnt > 0))
                --mHost3Cnt;
    #endif

            xSemaphoreGive(mutex);
        }

    protected:
        inline static SpiPatcher* InstanceHost2 = nullptr;
        inline static SpiPatcher* InstanceHost3 = nullptr;

    private:
        SpiPatcherHandle* mCurHandle;
        SemaphoreHandle_t mutex;
        StaticSemaphore_t mutex_buffer;
        uint8_t mHost2Cnt;
        uint8_t mHost3Cnt;
        spi_host_device_t mDev;
        esp_err_t mBusState;
        spi_bus_config_t mBusConfig;
        uint8_t mDevices;
};

#endif /*__SPIPATCHER_HPP__*/
