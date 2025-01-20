//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __PUB_MQTT_IV_DATA_H__
#define __PUB_MQTT_IV_DATA_H__

#include <array>
#include "../utils/dbg.h"
#include "../hm/HmSystem.hpp"
#include "pubMqttDefs.h"

typedef std::function<void(const char *subTopic, const char *payload, bool retained, uint8_t qos)> pubMqttPublisherType;

struct sendListCmdIv {
    uint8_t cmd;
    Inverter *iv;
    sendListCmdIv(uint8_t a, Inverter *i) : cmd(a), iv(i) {}
};

class PubMqttIvData {
    private: /*types*/
        enum class State : uint8_t {
            Idle,
            Start,
            FindNextIv,
            SendData,
            SendTotals,
            N
        };

    public:
        PubMqttIvData(IApp *app, HmSystem *sys, uint32_t *utcTimestamp, std::queue<sendListCmdIv> *sendList)
            : mApp {app}
            , mSys {sys}
            , mCfg {nullptr}
            , mUtcTimestamp {utcTimestamp}
            , mSendList {sendList}

            , mState {State::Idle}
            , mTotal{}
            , mSubTopic{}
            , mVal{}
        {}

        void setup(SettingMqtt *cfg) {
            mCfg = cfg;
            mState = State::Idle;
            mYldTotalStore = 0;

            mRTRDataHasBeenSent = false;

            mTable[(uint8_t)State::Idle]       = &PubMqttIvData::stateIdle;
            mTable[(uint8_t)State::Start]      = &PubMqttIvData::stateStart;
            mTable[(uint8_t)State::FindNextIv] = &PubMqttIvData::stateFindNxtIv;
            mTable[(uint8_t)State::SendData]   = &PubMqttIvData::stateSend;
            mTable[(uint8_t)State::SendTotals] = &PubMqttIvData::stateSendTotals;
        }

        void loop() {
            (this->*mTable[(uint8_t)mState])();
            yield();
        }

        void resetYieldDay() {
            mYldTotalStore = 0;
        }

        bool start() {
            if(State::Idle != mState)
                return false;

            mRTRDataHasBeenSent = false;
            mState = State::Start;
            return true;
        }

        void setPublishFunc(pubMqttPublisherType cb) {
            mPublish = cb;
        }

    private:
        typedef void (PubMqttIvData::*StateFunction)();

        void stateIdle() {
            ; // nothing to do
        }

        void stateStart() {
            mLastIvId = 0;
            mTotalFound = false;
            mSendTotalYd = true;
            mAllTotalFound = true;
            mAtLeastOneWasntSent = false;
            if(!mSendList->empty()) {
                mCmd = mSendList->front().cmd;
                // mSendList->front().iv; -> info was never used here!

                if((RealTimeRunData_Debug != mCmd) || !mRTRDataHasBeenSent) { // send RealTimeRunData only once
                    mSendTotals = (RealTimeRunData_Debug == mCmd);
                    memset(mTotal, 0, sizeof(float) * 5);
                    mState = State::FindNextIv;
                } else
                    mSendList->pop();
            } else
                mState = State::Idle;
        }

        void stateFindNxtIv() {
            bool found = false;

            for (; mLastIvId < mSys->getNumInverters(); mLastIvId++) {
                mIv = mSys->findInverterById(mLastIvId);
                if (NULL != mIv) {
                    if (mIv->enableCommunication) {
                        found = true;
                        break;
                    }
                }
            }

            mLastIvId++;

            mPos = 0;
            if(found) {
                record_t *rec = mIv->getRecordStruct(mCmd);
                if(MqttSentStatus::NEW_DATA == rec->mqttSentStatus) {
                    snprintf(mSubTopic.data(), mSubTopic.size(), "%s/last_success", mIv->name);
                    snprintf(mVal.data(), mVal.size(), "%d", mIv->getLastTs(rec));
                    mPublish(mSubTopic.data(), mVal.data(), true, QOS_0);

                    if((mIv->info.generation == AhoyLib::Generation::HMS) || (mIv->info.generation == AhoyLib::Generation::HMT)) {
                        snprintf(mSubTopic.data(), mSubTopic.size(), "%s/rssi", mIv->name);
                        snprintf(mVal.data(), mVal.size(), "%d", mIv->rssi);
                        mPublish(mSubTopic.data(), mVal.data(), false, QOS_0);
                    }
                    rec->mqttSentStatus = MqttSentStatus::LAST_SUCCESS_SENT;
                }

                mIv->isProducing(); // recalculate status
                mState = State::SendData;
            } else if(mSendTotals && mTotalFound && mAtLeastOneWasntSent) {
                if(mYldTotalStore > mTotal[2])
                    mSendTotalYd = false; // don't send yield total if last value was greater
                else
                    mYldTotalStore = mTotal[2];

                mState = State::SendTotals;
            } else {
                mSendList->pop();
                mState = State::Start;
            }
        }

        void stateSend() {
            record_t *rec = mIv->getRecordStruct(mCmd);
            if(rec == NULL) {
                if (mCmd != GetLossRate)
                    DPRINT(DBG_WARN, "unknown record to publish!");
                return;
            }

            if(mPos < rec->length) {
                bool retained = false;
                if (RealTimeRunData_Debug == mCmd) {
                    if((FLD_YT == rec->assign[mPos].fieldId) || (FLD_YD == rec->assign[mPos].fieldId))
                        retained = true;

                    // calculate total values for RealTimeRunData_Debug
                    if (CH0 == rec->assign[mPos].ch) {
                        if(mIv->getStatus() != InverterStatus::OFF) {
                            mTotalFound = true;
                            switch (rec->assign[mPos].fieldId) {
                                case FLD_PAC:
                                    mTotal[0] += mIv->getValue(mPos, rec);
                                    break;
                                case FLD_YT:
                                    mTotal[1] += mIv->getValue(mPos, rec);
                                    break;
                                case FLD_YD: {
                                    mTotal[2] += mIv->getValue(mPos, rec);
                                    break;
                                }
                                case FLD_PDC:
                                    mTotal[3] += mIv->getValue(mPos, rec);
                                    break;
                            }
                        } else
                            mAllTotalFound = false;
                    }
                }

                if (MqttSentStatus::LAST_SUCCESS_SENT == rec->mqttSentStatus) {
                    mAtLeastOneWasntSent = true;
                    if(InverterDevInform_All == mCmd) {
                        snprintf(mSubTopic.data(), mSubTopic.size(), "%s/firmware", mIv->name);
                        snprintf(mVal.data(), mVal.size(), "{\"version\":%d,\"build_year\":\"%d\",\"build_month_day\":%d,\"build_hour_min\":%d,\"bootloader\":%d}",
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_FW_VERSION, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_FW_BUILD_YEAR, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_FW_BUILD_MONTH_DAY, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_FW_BUILD_HOUR_MINUTE, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_BOOTLOADER_VER, rec)));
                    } else if(InverterDevInform_Simple == mCmd) {
                        snprintf(mSubTopic.data(), mSubTopic.size(), "%s/hardware", mIv->name);
                        snprintf(mVal.data(), mVal.size(), "{\"part\":%d,\"version\":\"%d\",\"grid_profile_code\":%d,\"grid_profile_version\":%d}",
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_PART_NUM, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_HW_VERSION, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_GRID_PROFILE_CODE, rec)),
                            static_cast<int>(mIv->getChannelFieldValue(CH0, FLD_GRID_PROFILE_VERSION, rec)));
                    } else {
                        if (!mCfg->json) {
                            snprintf(mSubTopic.data(), mSubTopic.size(), "%s/ch%d/%s", mIv->name, rec->assign[mPos].ch, fields[rec->assign[mPos].fieldId]);
                            snprintf(mVal.data(), mVal.size(), "%g", ah::round3(mIv->getValue(mPos, rec)));
                        } else {
                            if (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[mPos].fieldId) {
                                uint8_t qos = (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[mPos].fieldId) ? QOS_2 : QOS_0;
                                snprintf(mSubTopic.data(), mSubTopic.size(), "%s/%s", mIv->name, fields[rec->assign[mPos].fieldId]);
                                snprintf(mVal.data(), mVal.size(), "%g", ah::round3(mIv->getValue(mPos, rec)));
                                mPublish(mSubTopic.data(), mVal.data(), retained, qos);
                            }
                        }
                    }

                    if ((InverterDevInform_All == mCmd) || (InverterDevInform_Simple == mCmd) || !mCfg->json)
                    {
                        uint8_t qos = (FLD_ACT_ACTIVE_PWR_LIMIT == rec->assign[mPos].fieldId) ? QOS_2 : QOS_0;
                        if((FLD_EVT != rec->assign[mPos].fieldId) && (FLD_LAST_ALARM_CODE != rec->assign[mPos].fieldId))
                            mPublish(mSubTopic.data(), mVal.data(), retained, qos);
                    }
                }
                mPos++;
            } else {
                if (MqttSentStatus::LAST_SUCCESS_SENT == rec->mqttSentStatus) {
                    if (mCfg->json && (RealTimeRunData_Debug == mCmd)) {
                        DynamicJsonDocument doc(300);

                        for (mPos = 0; mPos < rec->length; mPos++) {
                            doc[fields[rec->assign[mPos].fieldId]] = ah::round3(mIv->getValue(mPos, rec));

                            bool publish = false;
                            if (mPos != (rec->length - 1)) { // not last one
                                if (rec->assign[mPos].ch != rec->assign[mPos+1].ch)
                                    publish = true;
                            } else
                                publish = true;

                            if (publish) {
                                doc[F("ts")] = rec->ts;
                                // if next channel or end->publish
                                serializeJson(doc, mVal.data(), mVal.size());
                                snprintf(mSubTopic.data(), mSubTopic.size(), "%s/ch%d", mIv->name, rec->assign[mPos].ch);
                                mPublish(mSubTopic.data(), mVal.data(), false, QOS_0);
                                doc.clear();
                            }
                        }
                    }

                    sendRadioStat(rec->length);
                    rec->mqttSentStatus = MqttSentStatus::DATA_SENT;
                }
                mState = State::FindNextIv;
            }
        }

        inline void sendRadioStat(uint8_t start) {
            snprintf(mSubTopic.data(), mSubTopic.size(), "%s/radio_stat", mIv->name);
            snprintf(mVal.data(), mVal.size(), "{\"tx\":%d,\"success\":%d,\"fail\":%d,\"no_answer\":%d,\"retransmits\":%d,\"lossIvRx\":%d,\"lossIvTx\":%d,\"lossDtuRx\":%d,\"lossDtuTx\":%d}",
                mIv->radioStatistics.txCnt,
                mIv->radioStatistics.rxSuccess,
                mIv->radioStatistics.rxFail,
                mIv->radioStatistics.rxFailNoAnswer,
                mIv->radioStatistics.retransmits,
                mIv->radioStatistics.ivLoss,
                mIv->radioStatistics.ivSent,
                mIv->radioStatistics.dtuLoss,
                mIv->radioStatistics.dtuSent);
            mPublish(mSubTopic.data(), mVal.data(), false, QOS_0);
        }

        void stateSendTotals() {
            mRTRDataHasBeenSent = true;
            if(mPos < 5) {
                uint8_t fieldId;
                bool retained = true;
                switch (mPos) {
                    default:
                    case 0:
                        fieldId = FLD_PAC;
                        retained = false;
                        break;
                    case 1:
                        if(!mAllTotalFound) {
                            mPos++;
                            return;
                        }
                        fieldId = FLD_YT;
                        break;
                    case 2:
                        if((!mAllTotalFound) || (!mSendTotalYd)) {
                            mPos++;
                            return;
                        }
                        fieldId = FLD_YD;
                        break;
                    case 3:
                        fieldId = FLD_PDC;
                        retained = false;
                        break;
                    case 4:
                        fieldId = FLD_MP;
                        retained = false;
                        mTotal[4] = mApp->getTotalMaxPower().second;
                        break;
                }
                if (!mCfg->json) {
                    snprintf(mSubTopic.data(), mSubTopic.size(), "total/%s", fields[fieldId]);
                    snprintf(mVal.data(), mVal.size(), "%g", ah::round3(mTotal[mPos]));
                    mPublish(mSubTopic.data(), mVal.data(), retained, QOS_0);
                }
                mPos++;
            } else {
                if (mCfg->json) {
                    int type[5] = {FLD_PAC, FLD_YT, FLD_YD, FLD_PDC, FLD_MP};
                    snprintf(mVal.data(), mVal.size(), "{");

                    for (mPos = 0; mPos < 5; mPos++) {
                        snprintf(mSubTopic.data(), mSubTopic.size(), "\"%s\":%g", fields[type[mPos]], ah::round3(mTotal[mPos]));
                        strcat(mVal.data(), mSubTopic.data());
                        if (mPos < 4)
                            strcat(mVal.data(), ",");
                        else
                            strcat(mVal.data(), "}");
                    }
                    mPublish("total", mVal.data(), true, QOS_0);
                }
                mSendList->pop();
                mSendTotals = false;
                mState = State::Idle;
            }
        }

    private:
        IApp *mApp;
        HmSystem *mSys;
        SettingMqtt *mCfg;
        uint32_t *mUtcTimestamp;
        std::queue<sendListCmdIv>* mSendList;

        State mState;

        pubMqttPublisherType mPublish;
        StateFunction mTable[(uint8_t)State::N];

        uint8_t mCmd = 0;
        uint8_t mLastIvId = 0;
        bool mSendTotals = false, mTotalFound = false, mAllTotalFound = false;
        bool mSendTotalYd = false, mAtLeastOneWasntSent = false;
        float mTotal[5], mYldTotalStore = 0;

        Inverter *mIv = nullptr;
        uint8_t mPos = 0;
        bool mRTRDataHasBeenSent = false;

        std::array<char, (32 + MAX_NAME_LENGTH + 1)> mSubTopic;
        std::array<char, 300> mVal;

};

#endif /*__PUB_MQTT_IV_DATA_H__*/
