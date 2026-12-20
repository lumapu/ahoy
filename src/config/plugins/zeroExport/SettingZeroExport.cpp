//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#if defined(ENABLE_PLUGIN_ZEROEXPORT)

    #include "config/plugins/zeroExport/SettingZeroExport.h"
    #include "plugins/zeroExport/ZeroExport.h"
    #include "plugins/zeroExport/ZeroExport_Cfg.h"

SettingZeroExport::SettingZeroExport()
    : enabled {false}
    , sleep {} // , log_over_webserial {}
               // , log_over_mqtt {}
    , debug {} {}

const char* SettingZeroExport::getKey() {
    constexpr static const char* const key = "ze";
    return key;
}

SettingChanges::SettingChange SettingZeroExport::getChangeFlag() const { return SettingChange::ZeroExport; }

void SettingZeroExport::toJson(JsonObject obj, bool includePassword) {
    obj["enabled"] = this->enabled;
    // obj["log_over_webserial"] = this->log_over_webserial;
    // obj["log_over_mqtt"] = this->log_over_mqtt;
    obj["debug"]   = this->debug;
    JsonArray cfgs = obj["cfgs"].to<JsonArray>();
    if (nullptr != this->ze) {
        ze->sortBy(&ZeroExport_Cfg::pos);
        uint8_t pos = 0;
        ze->forEachCfg([cfgs, &pos](ZeroExport_Cfg& grp) {
            JsonObject objCfg = cfgs.add<JsonObject>();

            // General
            objCfg["id"]      = grp.id;
            objCfg["pos"]     = pos++;
            objCfg["enabled"] = grp.enabled;
            objCfg["name"]    = grp.name;

            // Powermeter
            objCfg["pmId"]       = grp.pmId;
            objCfg["pmValues"]   = grp.pmValues;
            objCfg["pmFunction"] = (uint8_t)grp.pmFunction;

            // Inverters
            JsonArray ivArr = objCfg["inverters"].to<JsonArray>();
            uint8_t posIv   = 0;
            grp.loopThroughInverters([ivArr, &posIv](ZeroExport_Cfg_Inverter* iv) {
                JsonObject oi     = ivArr.add<JsonObject>();
                oi["id"]          = inverterRef(iv->id, iv->serial);
                oi["pos"]         = posIv++;
                oi["enabled"]     = iv->enabled;
                oi["powerMin"]    = iv->powerMin;
                oi["powerMax"]    = iv->powerMax;
                oi["turnOff"]     = iv->turnOff;
                oi["invPmTarget"] = (uint8_t)iv->invPmTarget;
                return true; // continue forEachCfg
            });

            // Battery
            objCfg["batEnabled"] = grp.batEnabled;
            objCfg["batId"]      = (uint8_t)grp.batId;

            // Advanced
            objCfg["setPoint"]       = grp.setPoint;
            objCfg["minimum"]        = grp.minimum;
            objCfg["powerTolerance"] = grp.powerTolerance;
            objCfg["powerMax"]       = grp.powerMax;

            // PID controller
            objCfg["Kp"] = grp.Kp;
            objCfg["Ki"] = grp.Ki;
            objCfg["Kd"] = grp.Kd;

            // ...
            objCfg["prioFunction"] = (uint8_t)grp.prioFunction;

            return true; // continue loopThroughGroups
        });
    }
}

void SettingZeroExport::fromJson(JsonObject obj, bool fromFile) {
    getVal<bool>(obj, "enabled", &this->enabled);
    // getVal<bool>(obj, "log_over_webserial", &this->log_over_webserial);
    // getVal<bool>(obj, "log_over_mqtt", &this->log_over_mqtt);
    getVal<bool>(obj, "debug", &this->debug);
    if (!obj["cfgs"].isNull()) {
        for (uint8_t i = 0; i < obj["cfgs"].size(); i++) {
            JsonObject cfg = obj["cfgs"][i];
            if (cfg.isNull())
                continue;

            uint8_t id = 255;
            int8_t pos = -2;
            getVal<uint8_t>(cfg, "id", &id);
            getVal<int8_t>(cfg, "pos", &pos);

            ZeroExport_Cfg* oldCfg = this->ze->findCfgById(id);

            if (-1 == pos) {
                if (oldCfg != nullptr)
                    this->ze->removeCfg(oldCfg);
            } else {
                bool modified = true; // needed if config is read from LittleFS
                getVal<bool>(cfg, "modified", &modified);

                if (modified) {
                    // keep config, if inverters in group not available any more, config will be disabled automatically
                    if (!fromFile && oldCfg != nullptr) {
                        const JsonVariantConst pmId    = cfg["pmId"];
                        const JsonArrayConst inverters = cfg["inverters"];
                        bool complete                  = !pmId.isNull() && pmId != "" && !inverters.isNull();
                        for (JsonObjectConst iv : inverters)
                            complete = complete && !iv["id"].isNull();

                        if (!complete) {
                            oldCfg->enabled = false;
                            Log.warn(DebugPrint::Function::ZeroExport, "Ignoring incomplete configuration for group %u",
                                     id);
                            continue;
                        }
                    }

                    if (255 == id)
                        id = this->ze->getNextId();

                    // Create a new temporary configuration
                    auto grp = std::make_unique<ZeroExport_Cfg>(id);
                    if (pos >= 0)
                        grp->pos = pos;
                    else if (oldCfg != nullptr)
                        grp->pos = oldCfg->pos;

                    // General
                    getVal<bool>(cfg, "enabled", &grp->enabled);
                    getChar(cfg, "name", grp->name, ZeroExport_Cfg::MaxLengthName);

                    // Powermeter
                    getVal<uint8_t>(cfg, "pmId", &grp->pmId);
                    getVal<uint8_t>(cfg, "pmValues", &grp->pmValues);
                    getVal<uint8_t>(cfg, "pmFunction", (uint8_t*)(&grp->pmFunction));

                    // Inverters
                    grp->clearInverters(); // hard but effective ;-)
                    if (!cfg["inverters"].isNull()) {
                        for (uint8_t j = 0; j < cfg["inverters"].size(); j++) {
                            JsonObject ivObj  = cfg["inverters"][j];
                            uint8_t idIv      = grp->getNumberOfInverters();
                            uint64_t serialIv = 0;
                            int8_t posIv      = -2;
                            if (!ivObj["id"].isNull())
                                inverterFromRef(ivObj["id"].as<uint64_t>(), idIv, serialIv);
                            ZeroExport_Cfg_Inverter* iv = grp->addInverter(idIv);
                            iv->serial                  = serialIv;
                            getVal<int8_t>(ivObj, "pos", &posIv);

                            if (-1 == posIv)
                                grp->removeInverter(iv);
                            else {
                                iv->pos = posIv;
                                getVal<bool>(ivObj, "enabled", &iv->enabled);
                                getVal<uint16_t>(ivObj, "powerMin", &iv->powerMin);
                                getVal<uint16_t>(ivObj, "powerMax", &iv->powerMax);
                                getVal<bool>(ivObj, "turnOff", &iv->turnOff);
                                getVal<uint8_t>(ivObj, "invPmTarget", (uint8_t*)(&iv->invPmTarget));
                            }
                        }
                    }

                    // Battery
                    getVal<bool>(cfg, "batEnabled", &grp->batEnabled);
                    getVal<uint8_t>(cfg, "batId", &grp->batId);

                    // Advanced
                    getVal<int32_t>(cfg, "setPoint", &grp->setPoint);
                    getVal<bool>(cfg, "minimum", &grp->minimum);
                    getVal<uint16_t>(cfg, "powerTolerance", &grp->powerTolerance);
                    getVal<uint16_t>(cfg, "powerMax", &grp->powerMax);

                    // PID controller
                    getVal<uint8_t>(cfg, "Kp", &grp->Kp);
                    getVal<uint8_t>(cfg, "Ki", &grp->Ki);
                    getVal<uint8_t>(cfg, "Kd", &grp->Kd);

                    // ...
                    getVal<uint8_t>(cfg, "prioFunction", (uint8_t*)(&grp->prioFunction));

                    // Replace the old configuration with the new one
                    if (oldCfg != nullptr)
                        this->ze->replaceCfg(std::move(grp));
                    else
                        this->ze->addCfg(std::move(grp));
                } else if (oldCfg != nullptr && pos >= 0)
                    oldCfg->pos = pos;
            }
        }
    }

    if (nullptr != this->ze) {
        this->ze->forEachCfg([](ZeroExport_Cfg& grp) {
            grp.loopThroughInverters([](ZeroExport_Cfg_Inverter* iv) {
                inverterFromRef(inverterRef(iv->id, iv->serial), iv->id, iv->serial);
                return true; // continue loopThroughInverters
            });
            return true; // continue forEachCfg
        });
    }
}

#endif /*ENABLE_PLUGIN_ZEROEXPORT*/
