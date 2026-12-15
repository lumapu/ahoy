//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __HMSYSTEM_HPP__
    #define __HMSYSTEM_HPP__

    #include <memory>
    #include <functional>

    #include "core/Component.hpp"
    #include "plugins/MaxPower.hpp"

    #include "dataManager/Subscriber/AggregatorSubscriber.hpp"

    #include "hm/common/AhoyTypes.hpp"
    #include "hm/AhoyInverterInfo.hpp"

    #include "hm/Radio.hpp"
    #include "hm/HmInverter.hpp"

class HmSystem : public Component {
    public: /* types */
        using HmSerial   = AhoyLib::HmSerial;
        using Generation = AhoyLib::Generation;

    private: /* types */
        static constexpr bool CheckAvail = true;

    public:
        HmSystem(IApp* app);
        virtual ~HmSystem() = default;

        // delete copy constructor
        HmSystem(const HmSystem&)            = delete;
        HmSystem& operator=(const HmSystem&) = delete;

        void setup(const uint16_t sendInterval, const uint8_t resetTimeHour, const uint8_t resetTimeMinute);
        uint32_t loop();

        void handleRadioIntr(Radio::Type type);

        bool addRadio(std::unique_ptr<Radio> radio);
        bool removeRadio(Radio::Type type);
        std::shared_ptr<Radio> getRadio(Radio::Type type);
        void loopThroughRadios(std::function<void(Radio* radio)> cb);

        Inverter* addInverter(const HmSerial& serial);
        bool removeInverter(Inverter* inverter);
        Inverter* findInverterByRadioId(const uint8_t buf[]);
        Inverter* findInverterBySerial(const HmSerial& serial);
        Inverter* findInverterById(uint8_t id);
        // HmInverter *getInverterByPos(uint8_t pos, bool check = true);
        uint8_t getNumInverters(void);
        void loopThroughInverters(std::function<void(Inverter* iv)> cb);
        void sortInverters();

        std::pair<uint32_t, float> getTotalMaxPower();

    private:
        void calcNextZeroTrigger();
        void zeroIvValues();
        void aggregation(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data);

    private:
        IApp* app;
        std::vector<std::shared_ptr<Radio>> radios;
        std::vector<std::unique_ptr<Inverter>> inverters;
        DataManagement::AggregatorSubscriber aggregatorSubscriber;

        uint16_t sendInterval;
        uint8_t resetTimeHour;
        uint8_t resetTimeMinute;

        MaxPower maxPower;

        uint8_t zeroValuesTimerId;
};

#endif /*__HMSYSTEM_HPP__*/
