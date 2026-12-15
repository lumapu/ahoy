//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __FLATMAP_HPP__
    #define __FLATMAP_HPP__

    #include <algorithm>
    #include <cstddef>
    #include <utility>
    #include <vector>

namespace DataManagement {

template <typename Key, typename Value, size_t GrowStep = 32> class FlatMap {
    public:
        using value_type     = std::pair<Key, Value>;
        using container      = std::vector<value_type>;
        using iterator       = typename container::iterator;
        using const_iterator = typename container::const_iterator;

        iterator begin() { return items.begin(); }
        iterator end() { return items.end(); }
        const_iterator begin() const { return items.begin(); }
        const_iterator end() const { return items.end(); }

        size_t size() const { return items.size(); }
        bool empty() const { return items.empty(); }

        void clear() {
            items.clear();
            items.shrink_to_fit();
        }

        iterator find(const Key& key) {
            iterator it = lowerBound(key);
            return ((it != items.end()) && !(key < it->first)) ? it : items.end();
        }

        const_iterator find(const Key& key) const {
            const_iterator it = lowerBound(key);
            return ((it != items.end()) && !(key < it->first)) ? it : items.end();
        }

        Value& operator[](const Key& key) {
            iterator it = lowerBound(key);
            if ((it != items.end()) && !(key < it->first))
                return it->second;

            if (items.size() == items.capacity()) {
                const size_t pos = static_cast<size_t>(it - items.begin());
                items.reserve(items.capacity() + GrowStep);
                it = items.begin() + pos;
            }
            return items.insert(it, value_type(key, Value()))->second;
        }

        size_t erase(const Key& key) {
            iterator it = find(key);
            if (it == items.end())
                return 0;
            items.erase(it);
            return 1;
        }

    private:
        iterator lowerBound(const Key& key) {
            return std::lower_bound(items.begin(), items.end(), key,
                                    [](const value_type& a, const Key& k) { return a.first < k; });
        }

        const_iterator lowerBound(const Key& key) const {
            return std::lower_bound(items.begin(), items.end(), key,
                                    [](const value_type& a, const Key& k) { return a.first < k; });
        }

    private:
        container items;
};

} // namespace DataManagement

#endif /*__FLATMAP_HPP__*/
