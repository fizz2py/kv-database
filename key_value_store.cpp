#include "key_value_store.hpp"

#include <algorithm>

namespace kvdb
{
    KeyValueStore::KeyValueStore()
    {
        // Pre-reserve bucket space to avoid repeated rehashing as the
        // store grows.
        store_.reserve(1024);
    }

    void KeyValueStore::create(const std::string& key, const std::string& value)
    {
        if (key.empty())
        {
            throw EmptyKeyException();
        }

        if (store_.find(key) != store_.end())
        {
            throw DuplicateKeyException(key);
        }

        store_[key] = value;
    }

    const std::string& KeyValueStore::read(const std::string& key) const
    {
        auto it = store_.find(key);
        if (it == store_.end())
        {
            throw KeyNotFoundException(key);
        }
        return it->second;
    }

    void KeyValueStore::update(const std::string& key, const std::string& newValue)
    {
        auto it = store_.find(key);
        if (it == store_.end())
        {
            throw KeyNotFoundException(key);
        }
        it->second = newValue;
    }

    void KeyValueStore::remove(const std::string& key)
    {
        const size_t erasedCount = store_.erase(key);
        if (erasedCount == 0)
        {
            throw KeyNotFoundException(key);
        }
    }

    std::vector<std::pair<std::string, std::string>> KeyValueStore::listAll() const
    {
        std::vector<std::pair<std::string, std::string>> result(store_.begin(), store_.end());

        std::sort(result.begin(), result.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });

        return result;
    }

    size_t KeyValueStore::count() const
    {
        return store_.size();
    }

} // namespace kvdb
