//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __CONFIGREGISTRY_HPP__
    #define __CONFIGREGISTRY_HPP__

    #include <vector>
    #include <queue>
    #include <cstdint>
    #include <memory>
    #include <functional>
    #include <algorithm>

    #include <Arduino.h>

template <typename T> class ConfigRegistry {
    public:                                                         /* types */
        static constexpr uint32_t DeferedDeleteTimeout = 10 * 1000; // milliseconds

    public:
        ConfigRegistry() {}
        virtual ~ConfigRegistry() = default;

        void cleanDeferredCfgDeletes() {
            uint32_t now = millis();

            while (!deferredCfgDeletes.empty()) {
                auto& [type, timestamp] = deferredCfgDeletes.front();

                if (static_cast<int32_t>(now - timestamp) >= 0) { // correct even with millis() overflow
                    deferredCfgDeletes.pop();
                } else
                    break;
            }
        }

        size_t getNumberOfCfgs() const { return this->cfgs.size(); }

        uint8_t getNextId() {
            uint8_t id = 0;

            // check for gaps
            for (; id < this->cfgs.size(); id++) {
                if (nullptr == findCfgById(id))
                    return id;
            }

            return id + 1; // next id must be size of cfgs + 1
        }

        T* addCfg(std::unique_ptr<T> cfg) {
            T* retval = nullptr;

            this->cfgs.push_back(std::move(cfg));
            retval = this->cfgs.back().get();

            return retval;
        }

        bool replaceCfg(std::unique_ptr<T> newCfg) {
            bool retval = false;
            auto it =
                std::find_if(cfgs.begin(), cfgs.end(), [&newCfg](const auto& cit) { return cit->id == newCfg->id; });

            if (it != cfgs.end()) {
                newCfg->generation = it->get()->generation + 1;

                T* old = it->release();

                *it    = std::move(newCfg);
                retval = true;

                this->deferredCfgDeletes.emplace(std::move(old), millis() + DeferedDeleteTimeout);
            }

            return retval;
        }

        bool removeCfg(T* cfg) {
            bool retval = false;
            auto it     = std::find_if(cfgs.begin(), cfgs.end(), [cfg](const auto& cit) { return cit->id == cfg->id; });

            if (it != cfgs.end()) {
                T* old = it->release();

                it     = this->cfgs.erase(it);
                retval = true;

                this->deferredCfgDeletes.emplace(std::move(old), millis() + DeferedDeleteTimeout);
            }

            return retval;
        }

        T* findCfgById(uint8_t id) const {
            auto it = std::find_if(cfgs.begin(), cfgs.end(), [id](const auto& cit) { return cit->id == id; });
            return (it != cfgs.end()) ? it->get() : nullptr;
        }

        void forEachCfg(const std::function<bool(T&)>& cb) {
            for (auto&& cfg : this->cfgs) {
                if (!cb(*cfg))
                    break;
            }
        }

        template <typename Member> void sortBy(Member T::*member) {
            std::sort(cfgs.begin(), cfgs.end(), [member](const std::unique_ptr<T>& a, const std::unique_ptr<T>& b) {
                return a.get()->*member < b.get()->*member;
            });
        }

    protected:
        std::vector<std::unique_ptr<T>> cfgs;
        std::queue<std::pair<std::unique_ptr<T>, uint32_t>> deferredCfgDeletes;
};

#endif /*__CONFIGREGISTRY_HPP__*/
