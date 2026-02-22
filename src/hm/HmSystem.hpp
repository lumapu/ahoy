//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HMSYSTEM_HPP__
#define __HMSYSTEM_HPP__

#include <memory>
#include <functional>

#include "../core/Component.hpp"
#include "../plugins/SunEvents.hpp"
#include "../plugins/MaxPower.hpp"

#include "../dataManager/Subscriber/AggregatorSubscriber.hpp"

#include "common/AhoyTypes.hpp"
#include "AhoyInverterInfo.hpp"

#include "Radio.hpp"
#include "HmInverter.hpp"


class HmSystem : public Component {
    public: /* types */
        using HmSerial = AhoyLib::HmSerial;
        using Generation = AhoyLib::Generation;
        using OnIvAddedEvent = std::function<void(Inverter *iv)>;

    private: /* types */
        static constexpr bool CheckAvail = true;
        static constexpr bool SkipYieldDay = true;

    public:
        HmSystem(IApp* app, OnIvAddedEvent onIvAddedListener, SunEvents* sunEvents);
        virtual ~HmSystem() = default;

        void setup(const uint16_t sendInterval, const bool rstValsAtMidnight, const bool rstValsNotAvail, const bool rstValsCommStop, const bool rstValsCommStart, const bool rstIncludeMaxVals);
        void loop();

        void handleRadioIntr(Radio::Type type);

        bool addRadio(std::unique_ptr<Radio> radio);
        bool removeRadio(Radio::Type type);
        Radio* getRadio(Radio::Type type);
        void loopThroughRadios(std::function<void(Radio* radio)> cb);

        Inverter* addInverter(const HmSerial &serial);
        bool removeInverter(Inverter *inverter);
        Inverter *findInverterByRadioId(const uint8_t buf[]);
        Inverter *findInverterBySerial(const HmSerial &serial);
        Inverter *findInverterById(uint8_t id);
        // HmInverter *getInverterByPos(uint8_t pos, bool check = true);
        uint8_t getNumInverters(void);
        void loopThroughInverters(std::function<void(Inverter* iv)> cb);
        void sortInverters();

        void checkZeroValues();
        void checkInverterNightTime();
        void tickMidnight();

        std::pair<uint32_t, float> getTotalMaxPower();

    private:
        void zeroIvValues(bool checkAvail = false, bool skipYieldDay = true);
        void aggregation(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>& data);

    private:
        IApp* app;
        std::vector<std::unique_ptr<Radio>> radios;
        std::vector<std::unique_ptr<Inverter>> inverters;
        OnIvAddedEvent onIvAddedListener;
        SunEvents* sunEvents;
        DataManagement::AggregatorSubscriber aggregatorSubscriber;

        uint16_t sendInterval;
        bool rstValsAtMidnight;
        bool rstValsNotAvail;
        bool rstValsCommStop;
        bool rstValsCommStart;
        bool rstIncludeMaxVals;

        MaxPower maxPower;
};

#endif /*__HMSYSTEM_HPP__ */
