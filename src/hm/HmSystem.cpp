//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "HmSystem.hpp"


HmSystem::HmSystem(IApp* app, OnIvAddedEvent onIvAddedListener)
    : Component(Type::Hoymiles)
    , app {app}
    , radios {}
    , inverters {}
    , onIvAddedListener {onIvAddedListener}
{
    Inverter::App = app;
}

void HmSystem::loop() {
    for(auto&& radio : this->radios) {
        radio->loop();
    }
}

void HmSystem::handleRadioIntr(Radio::Type type) {
    if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(), [type](const auto &radio) -> bool { return radio->getRadioType() == type; }); lookup != this->radios.end())
    {
        Radio *radio = lookup->get();
        radio->handleIntr();
    }
}

bool HmSystem::addRadio(std::unique_ptr<Radio> radio) {
    bool retval = false;
    if ((retval = (radio != nullptr))) {
        Radio::Type type = radio->getRadioType();
        if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(), [type](const auto &radio) -> bool { return radio->getRadioType() == type; }); lookup != this->radios.end())
            retval = false; // radio already exists
        else {
            this->app->registerComponent(radio.get());
            this->radios.emplace_back(std::move(radio));
        }
    }
    return retval;
}

bool HmSystem::removeRadio(Radio::Type type) {
    bool retval = false;

    for (auto it = this->radios.begin(); it != this->radios.end();) {
        if((*it)->getRadioType() == type) {
            this->app->unregisterComponent((*it).get()->getType());
            for(auto&& iv : this->inverters) {
                if((*it)->isSupported(iv->getGeneration()))
                    iv->setRadio(nullptr);
            }
            it = this->radios.erase(it);
            retval = true;
        } else {
            ++it;
        }
    }

    return retval;
}

Radio* HmSystem::getRadio(Radio::Type type) {
    Radio* retval = nullptr;
    if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(), [type](const auto &radio) -> bool { return radio->getRadioType() == type; }); lookup != this->radios.end())
        retval = lookup->get();

    return retval;
}

void HmSystem::loopThroughRadios(std::function<void(Radio* radio)> cb) {
    for(auto&& radio : this->radios) {
        cb(radio.get());
    }
}

Inverter* HmSystem::addInverter(const HmSerial &serial) {
    Inverter* retval = nullptr;

    Log.debug(DebugPrint::Function::Inverter, "addInverter: serial: %012llX", serial.u64);

    std::unique_ptr<Inverter> inverter {new Inverter {serial}};
    Generation inverterGerneration = inverter->getGeneration();
    if (inverterGerneration != Generation::UNKOWN)
    if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(), [inverterGerneration](const auto &radio) -> bool { return radio->isSupported(inverterGerneration); }); lookup != this->radios.end())
    {
        Radio *radio = lookup->get();
        assert(radio);

        if(inverter->setRadio(radio)) {
            inverter->setIndex((uint8_t)this->inverters.size());
            retval = this->inverters.emplace_back(std::move(inverter)).get();
            if(nullptr != onIvAddedListener)
                onIvAddedListener(retval);
        }
    }

    return retval;
}

bool HmSystem::removeInverter(Inverter *inverter) {
    bool retval = false;
    uint8_t newIndex = 0;

    for (auto it = this->inverters.begin(); it != this->inverters.end();) {
        if((*it)->info.serial.u64 == inverter->info.serial.u64) {
            it = this->inverters.erase(it);
            retval = true;
        } else {
            (*it)->setIndex(newIndex++);
            ++it;
        }
    }

    return retval;
}

Inverter *HmSystem::findInverterByRadioId(const uint8_t buf[]) {
    Inverter* retval = nullptr;

    if (auto lookup = std::find_if(this->inverters.begin(), this->inverters.end(), [&buf](const std::unique_ptr<Inverter> &inverter) { return !memcmp(inverter->getRadioId().b + 1, buf, 4); }); lookup != this->inverters.end())
        retval = lookup->get();

    return retval;
}

Inverter *HmSystem::findInverterBySerial(const HmSerial &serial) {
    Inverter *retval = nullptr;

    if (auto lookup = std::find_if(this->inverters.begin(), this->inverters.end(), [&serial](const std::unique_ptr<Inverter> &inverter) { return inverter->info.serial.u64 == serial.u64; }); lookup != this->inverters.end())
        retval = lookup->get();

    return retval;
}

Inverter *HmSystem::findInverterById(uint8_t index) {
    Inverter *retval = nullptr;

    if (auto lookup = std::find_if(this->inverters.begin(), this->inverters.end(), [index](const std::unique_ptr<Inverter> &inverter) { return inverter->getIndex() == index; }); lookup != this->inverters.end())
        retval = lookup->get();

    return retval;
}


uint8_t HmSystem::getNumInverters(void)  {
    return static_cast<uint8_t>(this->inverters.size());
}

void HmSystem::loopThroughInverters(std::function<void(Inverter* iv)> cb) {
    for(auto&& iv : this->inverters) {
        cb(iv.get());
    }
}

void HmSystem::sortInverters() {
    std::sort(this->inverters.begin(), this->inverters.end(), [](const std::unique_ptr<Inverter>& a, const std::unique_ptr<Inverter>& b) {
        return a->getIndex() < b->getIndex();
    });
}
