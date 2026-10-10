//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "hm/HmSystem.hpp"
#include "utils/Scheduler.hpp"

HmSystem::HmSystem(IApp* app)
    : Component(Type::Dtu)
    , app {app}
    , radios {}
    , inverters {}
    , aggregatorSubscriber {[this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
        aggregation(std::move(data));
    }}
    , zeroValuesTimerId {Scheduler::InvalidTimerId} //
{}

void HmSystem::setup(const uint16_t sendInterval, const uint8_t resetTimeHour, const uint8_t resetTimeMinute) {
    this->sendInterval = sendInterval;

    this->resetTimeHour   = resetTimeHour;
    this->resetTimeMinute = resetTimeMinute;

    if ((this->resetTimeHour == 0) && (this->resetTimeMinute == 0))
        this->resetTimeHour = 24; // move to next day

    this->maxPower.setup(this->sendInterval);

    Timer.cancelTimer(this->zeroValuesTimerId);
    calcNextZeroTrigger();

    Data.subscribe(&this->aggregatorSubscriber);
}

uint32_t HmSystem::loop() {
    for (auto&& radio : this->radios) {
        radio->loop();
    }

    this->aggregatorSubscriber.processPending();

    return 0;
}

void HmSystem::handleRadioIntr(Radio::Type type) {
    if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(),
                                   [type](const auto& radio) -> bool { return radio->getRadioType() == type; });
        lookup != this->radios.end()) {
        Radio* radio = lookup->get();
        radio->handleIntr();
    }
}

bool HmSystem::addRadio(std::unique_ptr<Radio> radio) {
    bool retval = false;
    if ((retval = (radio != nullptr))) {
        Radio::Type type = radio->getRadioType();
        if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(),
                                       [type](const auto& radio) -> bool { return radio->getRadioType() == type; });
            lookup != this->radios.end())
            retval = false; // radio already exists
        else {
            this->radios.push_back(std::move(radio));
            auto r = getRadio(this->radios.back()->getRadioType());
            this->app->registerComponent(r.get());
        }
    }

    if (retval) {
        loopThroughInverters([this](Inverter* iv) {
            if (!iv->getRadio()) {
                auto radio = getRadio(this->radios.back()->getRadioType());

                if (radio && radio->isSupported(iv->getGeneration()))
                    iv->setRadio(radio);
            }
        });
    }

    return retval;
}

bool HmSystem::removeRadio(Radio::Type type) {
    bool retval = false;

    for (auto it = this->radios.begin(); it != this->radios.end();) {
        if ((*it)->getRadioType() == type) {
            this->app->unregisterComponent((*it).get()->getType());
            for (auto&& iv : this->inverters) {
                if ((*it)->isSupported(iv->getGeneration()))
                    iv->setRadio(nullptr);
            }
            it     = this->radios.erase(it);
            retval = true;
        } else {
            ++it;
        }
    }

    return retval;
}

std::shared_ptr<Radio> HmSystem::getRadio(Radio::Type type) {
    if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(),
                                   [type](const auto& radio) { return radio->getRadioType() == type; });
        lookup != this->radios.end()) {
        return *lookup;
    }

    return nullptr;
}

void HmSystem::loopThroughRadios(std::function<void(Radio* radio)> cb) {
    for (auto&& radio : this->radios) {
        cb(radio.get());
    }
}

Inverter* HmSystem::addInverter(const HmSerial& serial) {
    Inverter* retval = nullptr;

    Log.debug(DebugPrint::Function::Inverter, "addInverter: serial: %012llX", serial.u64);

    std::unique_ptr<Inverter> inverter {new Inverter {serial}};
    Generation inverterGerneration = inverter->getGeneration();
    std::shared_ptr<Radio> radio;

    if (inverterGerneration != Generation::UNKOWN)
        if (auto lookup = std::find_if(
                this->radios.begin(), this->radios.end(),
                [inverterGerneration](const auto& radio) -> bool { return radio->isSupported(inverterGerneration); });
            lookup != this->radios.end()) {
            radio = *lookup;
            assert(radio);
        }

    inverter->setRadio(radio);
    inverter->setIndex((uint8_t)this->inverters.size());
    retval = this->inverters.emplace_back(std::move(inverter)).get();

    return retval;
}

bool HmSystem::removeInverter(Inverter* inverter) {
    bool retval      = false;
    uint8_t newIndex = 0;

    for (auto it = this->inverters.begin(); it != this->inverters.end();) {
        if ((*it)->info.serial.u64 == inverter->info.serial.u64) {
            it     = this->inverters.erase(it);
            retval = true;
        } else {
            (*it)->setIndex(newIndex++);
            ++it;
        }
    }

    return retval;
}

Inverter* HmSystem::findInverterByRadioId(const uint8_t buf[]) {
    Inverter* retval = nullptr;

    if (auto lookup = std::find_if(this->inverters.begin(), this->inverters.end(),
                                   [&buf](const std::unique_ptr<Inverter>& inverter) {
                                       return !memcmp(inverter->getRadioId().b + 1, buf, 4);
                                   });
        lookup != this->inverters.end())
        retval = lookup->get();

    return retval;
}

Inverter* HmSystem::findInverterBySerial(const HmSerial& serial) {
    Inverter* retval = nullptr;

    if (auto lookup = std::find_if(
            this->inverters.begin(), this->inverters.end(),
            [&serial](const std::unique_ptr<Inverter>& inverter) { return inverter->info.serial.u64 == serial.u64; });
        lookup != this->inverters.end())
        retval = lookup->get();

    return retval;
}

Inverter* HmSystem::findInverterById(uint8_t index) {
    Inverter* retval = nullptr;

    if (auto lookup =
            std::find_if(this->inverters.begin(), this->inverters.end(),
                         [index](const std::unique_ptr<Inverter>& inverter) { return inverter->getIndex() == index; });
        lookup != this->inverters.end())
        retval = lookup->get();

    return retval;
}

uint8_t HmSystem::getNumInverters(void) { return static_cast<uint8_t>(this->inverters.size()); }

void HmSystem::loopThroughInverters(std::function<void(Inverter* iv)> cb) {
    for (auto&& iv : this->inverters) {
        cb(iv.get());
    }
}

void HmSystem::sortInverters() {
    std::sort(this->inverters.begin(), this->inverters.end(),
              [](const std::unique_ptr<Inverter>& a, const std::unique_ptr<Inverter>& b) {
                  return a->getIndex() < b->getIndex();
              });
}

std::pair<uint32_t, float> HmSystem::getTotalMaxPower() { return this->maxPower.getTotalMaxPower(this->inverters); }

void HmSystem::calcNextZeroTrigger() {
    uint32_t utcTimestamp = Timer.getTimestamp();
    int32_t midnightToday = utcTimestamp + ah::getTimeOffset(utcTimestamp);
    midnightToday -= (midnightToday % 86400);
    uint32_t nextTrigger = midnightToday + (resetTimeHour * 3600) + (resetTimeMinute * 60);
    nextTrigger -= ah::getTimeOffset(utcTimestamp);

    this->zeroValuesTimerId = Timer.onceAt([this]() { zeroIvValues(); }, nextTrigger, "Zero values");
}

void HmSystem::zeroIvValues() {
    this->maxPower.reset();

    // reset aggregated daily max AC power independently of inverter availability
    DataManagement::SubscriptionTopic maxPowerTopic(
        static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterSum),
        static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
        static_cast<uint8_t>(AhoyLib::InverterField::MaxPower),
        0);
    Data.set(maxPowerTopic, 0.0f, DataManagement::DataRegistry::DefaultTtlInverterData);

    // set values to zero, except yield total
    loopThroughInverters([this](Inverter* iv) {
        if (!iv->enable)
            return; // skip to next inverter

        if (iv->checkAvailable())
            return; // inverter is still available

        iv->evtZeroRealtime = true;
    });

    calcNextZeroTrigger();
}

void HmSystem::aggregation(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    DataManagement::SubscriptionTopic lastTopic(255, 255, 255, 255);

    float sum                      = 0;
    uint32_t sumTimestamp          = 0;
    uint8_t producingInverterCount = 0;
    bool updateInverterNum         = false;
    for (const auto& [topic, point] : data) {
        if ((lastTopic.toUint32() >> 8) != topic.toUint32() >> 8) {           // compare except index
            if (lastTopic.category == DataManagement::SubscriptionTopic::ALL) // on first pass
                lastTopic = topic;
            else {
                // publish
                if (topic.field != static_cast<uint8_t>(AhoyLib::InverterField::PowerState))
                    Data.setAggregationData(lastTopic, sum, sumTimestamp);
            }
            sum          = point.value;
            sumTimestamp = point.timestamp;
        } else {
            if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::Rssi)) {
                if (point.value < sum) // find worst
                    sum = point.value;
            } else
                sum += point.value;

            if (point.timestamp > sumTimestamp) // always use newest timestamp
                sumTimestamp = point.timestamp;
        }

        if (topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PowerState)) {
            updateInverterNum = true;

            if (static_cast<Inverter::InverterStatus>(static_cast<uint8_t>(point.value)) ==
                Inverter::InverterStatus::Producing)
                producingInverterCount++;
        }
    }

    if (updateInverterNum) {
        lastTopic.subCategory = static_cast<uint8_t>(AhoyLib::InverterCategory::Total);
        lastTopic.field       = static_cast<uint8_t>(AhoyLib::InverterField::NumberOfActiveInverters);
        Data.setAggregationData(lastTopic, producingInverterCount, 1);
    } else {
        Data.setAggregationData(lastTopic, sum, sumTimestamp);

        // max AC power
        if (lastTopic.field == static_cast<uint8_t>(AhoyLib::InverterField::Power)) {
            DataManagement::SubscriptionTopic maxPowerTopic(
                static_cast<uint8_t>(DataManagement::SubscriptionTopic::Category::InverterSum),
                static_cast<uint8_t>(AhoyLib::InverterCategory::AcChannel),
                static_cast<uint8_t>(AhoyLib::InverterField::MaxPower), 0);
            DataManagement::DataPoint current;
            Data.getData(maxPowerTopic, current);
            if (current.value < sum)
                Data.set(maxPowerTopic, sum, DataManagement::DataRegistry::DefaultTtlInverterData);
        }
    }
}
