//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __HMSYSTEM_HPP__
#define __HMSYSTEM_HPP__

#include <memory>
#include <functional>

#include "../core/Component.hpp"
#include "common/AhoyTypes.hpp"

#include "AhoyInverterInfo.hpp"

#include "Radio.hpp"
#include "HmInverter.hpp"


class HmSystem : public Component {
    public: /* types */
        using HmSerial = AhoyLib::HmSerial;
        using Generation = AhoyLib::Generation;
        using OnIvAddedEvent = std::function<void(Inverter *iv)>;

    public:
        HmSystem(IApp* app, OnIvAddedEvent onIvAddedListener);
        virtual ~HmSystem() = default;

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

    private:
        IApp* app;
        std::vector<std::unique_ptr<Radio>> radios;
        std::vector<std::unique_ptr<Inverter>> inverters;
        OnIvAddedEvent onIvAddedListener;
};

#endif /*__HMSYSTEM_HPP__ */
