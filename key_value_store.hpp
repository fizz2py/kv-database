#ifndef KEY_VALUE_STORE_HPP
#define KEY_VALUE_STORE_HPP

#include <string>
#include <unordered_map>
#include <vector>
#include <utility>
#include <stdexcept>

namespace kvdb
{
   
    class KeyNotFoundException : public std::out_of_range
    {
    public:
        explicit KeyNotFoundException(const std::string& key)
            : std::out_of_range("Key not found: '" + key + "'") {}
    };

    class DuplicateKeyException : public std::invalid_argument
    {
    public:
        explicit DuplicateKeyException(const std::string& key)
            : std::invalid_argument("Key already exists: '" + key +
                                     "' (use update() to modify an existing key)") {}
    };

    class EmptyKeyException : public std::invalid_argument
    {
    public:
        EmptyKeyException() : std::invalid_argument("Key cannot be empty") {}
    };

    // -------------------------------------------------------------------
    // KeyValueStore
    //
    // Pure logic, no I/O. See src/key_value_store.cpp for the
    // implementation and complexity notes (unchanged from Week 3:
    // average-case O(1) CRUD via std::unordered_map).
    // -------------------------------------------------------------------
    class KeyValueStore
    {
    public:
        KeyValueStore();

        void create(const std::string& key, const std::string& value);
        const std::string& read(const std::string& key) const;
        void update(const std::string& key, const std::string& newValue);
        void remove(const std::string& key);

        // Returns all records sorted by key. Returning data (rather than
        // printing it) is what makes this testable -- GTest can assert on
        // the returned vector directly with no console output involved.
        std::vector<std::pair<std::string, std::string>> listAll() const;

        size_t count() const;

    private:
        std::unordered_map<std::string, std::string> store_;
    };

} // namespace kvdb

#endif // KEY_VALUE_STORE_HPP
