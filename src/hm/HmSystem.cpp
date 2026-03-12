//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "HmSystem.hpp"
#include "../utils/Scheduler.hpp"

HmSystem::HmSystem(IApp* app, SunEvents* sunEvents)
    : Component(Type::Dtu)
    , app {app}
    , radios {}
    , inverters {}
    , sunEvents {sunEvents}
    , aggregatorSubscriber { [this](std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) { aggregation(std::move(data)); }}
{
}

void HmSystem::setup(const uint16_t sendInterval, const bool rstValsAtMidnight, const bool rstValsNotAvail, const bool rstValsCommStop, const bool rstValsCommStart, const bool rstIncludeMaxVals) {
    this->sendInterval = sendInterval;
    this->rstValsAtMidnight = rstValsAtMidnight;
    this->rstValsNotAvail = rstValsNotAvail;
    this->rstValsCommStop = rstValsCommStop;
    this->rstValsCommStart = rstValsCommStart;
    this->rstIncludeMaxVals = rstIncludeMaxVals;

    this->maxPower.setup(this->sendInterval);

    Data.subscribe(&this->aggregatorSubscriber);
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

    if(retval) {
        loopThroughInverters([this](Inverter* iv) {
            if(iv->getRadio() == nullptr) {
                Radio *radio = getRadio(this->radios.back()->getRadioType());
                if(radio->isSupported(iv->getGeneration()))
                    iv->setRadio(radio);
            }
        });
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
    Radio *radio = nullptr;

    if (inverterGerneration != Generation::UNKOWN)
    if (auto lookup = std::find_if(this->radios.begin(), this->radios.end(), [inverterGerneration](const auto &radio) -> bool { return radio->isSupported(inverterGerneration); }); lookup != this->radios.end())
    {
        radio = lookup->get();
        assert(radio);
    }

    inverter->setRadio(radio);
    inverter->setIndex((uint8_t)this->inverters.size());
    retval = this->inverters.emplace_back(std::move(inverter)).get();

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

void HmSystem::checkZeroValues() {
    if (this->rstValsNotAvail)
        zeroIvValues(CheckAvail, SkipYieldDay);
}

void HmSystem::checkInverterNightTime() {
    bool restartTick = false;
    uint32_t zeroValues = 0;
    uint32_t nxtTrig = 0;
    uint32_t sunrise = this->sunEvents->getSunriseWithOffset();
    uint32_t sunset = this->sunEvents->getSunsetWithOffset();

    loopThroughInverters([this, &nxtTrig, &zeroValues, &restartTick, sunrise, sunset](Inverter* iv) {
        uint32_t timestamp = Timer.getTimestamp();

        iv->commEnabled = !iv->disableNightCommunication; // if sun.disNightCom is false, communication is always on
        if (!iv->commEnabled) {  // inverter communication only during the day
            if (timestamp < sunrise) { // current time is before communication start, set next trigger to communication start
                nxtTrig = sunrise;
                if(this->rstValsCommStart)
                    zeroValues = nxtTrig;
            } else {
                if (timestamp >= sunset) { // current time is past communication stop, nothing to do. Next update will be done at midnight by tickCalcSunrise
                    nxtTrig = 0;
                } else { // current time lies within communication start/stop time, set next trigger to communication stop
                    iv->commEnabled = true;
                    nxtTrig = sunset;
                }
            }
            if (nxtTrig != 0)
                restartTick = true;
        }

        if ((!iv->commEnabled) && (this->rstValsCommStop))
            zeroValues = timestamp + this->sendInterval;
    });

    if(restartTick) // at least one inverter
        Timer.onceAt([this]() { checkInverterNightTime(); }, nxtTrig, Scheduler::Type::InverterCommunication);

    if (0 != zeroValues) // at least one inverter
        Timer.onceAt([this]() { zeroIvValues(!CheckAvail, SkipYieldDay); }, zeroValues, Scheduler::Type::ZeroValues);
}


void HmSystem::tickMidnight() {
    loopThroughInverters([this](Inverter* iv) {
        // reset alarms
        if(Inverter::InverterStatus::Off == iv->getStatus())
            iv->reset();
    });

    if (this->rstValsAtMidnight)
        zeroIvValues(!CheckAvail, !SkipYieldDay);
}


std::pair<uint32_t, float> HmSystem::getTotalMaxPower() {
    return this->maxPower.getTotalMaxPower(this->inverters);
}


void HmSystem::zeroIvValues(bool checkAvail, bool skipYieldDay) {
    this->maxPower.reset();

    /*uint8_t payload[100];
    memset(payload, 0, 100);

    inverterProcessor.processPayload(q->iv, InverterDevInform_Simple, payload, q->iv->getParser(InverterDevInform_Simple).pyldLen, 0, 0);
    inverterProcessor.processPayload(q->iv, InverterDevInform_All, payload, q->iv->getParser(InverterDevInform_All).pyldLen, 0, 0);
    inverterProcessor.processPayload(q->iv, SystemConfigPara, payload, q->iv->getParser(SystemConfigPara).pyldLen, 0, 0);
    inverterProcessor.processPayload(q->iv, RealTimeRunData_Debug, payload, q->iv->getParser(RealTimeRunData_Debug).pyldLen, 0, 0);*/

    // set values to zero, except yields
    loopThroughInverters([this, checkAvail, skipYieldDay](Inverter* iv) {
        if (!iv->enable)
            return;  // skip to next inverter

        if (checkAvail) {
            if (Inverter::InverterStatus::Off != iv->getStatus())
                return;
        }

        /*record_t *rec = iv->getRecordStruct(RealTimeRunData_Debug);
        for(uint8_t ch = 0; ch <= iv->info.numCh; ch++) {
            uint8_t pos = 0;
            for(uint8_t fld = 0; fld < FLD_EVT; fld++) {
                switch(fld) {
                    case FLD_YD:
                        if(skipYieldDay)
                            continue;
                        else
                            break;
                    case FLD_YT:
                        continue;
                }
                pos = iv->getPosByChFld(ch, fld, rec);
                iv->setValue(pos, rec, 0.0f);
            }
            // zero max power and max temperature
            if(this->rstIncludeMaxVals) {
                pos = iv->getPosByChFld(ch, FLD_MP, rec);
                iv->setValue(pos, rec, 0.0f);
                pos = iv->getPosByChFld(ch, FLD_MT, rec);
                iv->setValue(pos, rec, 0.0f);
                iv->reset(true);
            } else
                iv->reset();
            iv->doCalculations();
        }

        this->onPayloadLoop(iv);*/
        #warning zero values in central data storage!
    });
}

void HmSystem::aggregation(std::map<DataManagement::SubscriptionTopic, DataManagement::DataPoint>&& data) {
    DataManagement::SubscriptionTopic lastTopic(255, 255, 255, 255);

    float sum = 0;
    uint8_t inverterCount = 0;
    bool updateInverterNum = false;
    for(const auto& [topic, point] : data) {
        if((lastTopic.toUint32() >> 8) != topic.toUint32() >> 8) { // compare except index
            if(lastTopic.category == DataManagement::SubscriptionTopic::ALL)  // on first pass
                lastTopic = topic;
            else {
                // publish
                if(topic.field != static_cast<uint8_t>(AhoyLib::InverterField::PowerState))
                    Data.setAggregationData(lastTopic, sum, 0);
            }
            sum = point.value;
        } else {
            if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::Rssi)) {
                if(point.value < sum) // find worst
                    sum = point.value;
            } else
                sum += point.value;
        }

        if(topic.field == static_cast<uint8_t>(AhoyLib::InverterField::PowerState)) {
            updateInverterNum = true;
            if(point.value != 0) // all states except off
                inverterCount++;
        }
    }


    if(updateInverterNum) {
        lastTopic.subCategory = static_cast<uint8_t>(AhoyLib::InverterCategory::Total);
        lastTopic.field = static_cast<uint8_t>(AhoyLib::InverterField::NumberOfActiveInverters);
        Data.setAggregationData(lastTopic, inverterCount, 0);
    } else
        Data.setAggregationData(lastTopic, sum, 0);
}
