
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <map>
#include <vector>
#include <stdexcept>
#include <algorithm>

class KeyNotFoundException : public std::runtime_error
{
public:
    explicit KeyNotFoundException(const std::string& key)
        : std::runtime_error("Key not found: '" + key + "'") {}
};

class DuplicateKeyException : public std::runtime_error
{
public:
    explicit DuplicateKeyException(const std::string& key)
        : std::runtime_error("Key already exists: '" + key +
                              "' (use UPDATE to modify an existing key)") {}
};

class InvalidCommandException : public std::runtime_error
{
public:
    explicit InvalidCommandException(const std::string& reason)
        : std::runtime_error("Invalid command: " + reason) {}
};

class EmptyKeyException : public std::runtime_error
{
public:
    EmptyKeyException() : std::runtime_error("Key cannot be empty") {}
};


class KeyValueStore
{
public:
    KeyValueStore()
    {
        
        store_.reserve(1024);
    }

    
    void create(const std::string& key, const std::string& value)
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

    
    const std::string& read(const std::string& key) const
    {
        auto it = store_.find(key);
        if (it == store_.end())
        {
            throw KeyNotFoundException(key);
        }
        return it->second;
    }

    void update(const std::string& key, const std::string& newValue)
    {
        auto it = store_.find(key);
        if (it == store_.end())
        {
            throw KeyNotFoundException(key);
        }
        it->second = newValue;
    }

    // DELETE: O(1) average case via unordered_map::erase(key).
    void remove(const std::string& key)
    {
        size_t erasedCount = store_.erase(key);
        if (erasedCount == 0)
        {
            throw KeyNotFoundException(key);
        }
    }

   
    void listAll() const
    {
        if (store_.empty())
        {
            std::cout << "(database is empty)\n";
            return;
        }

        std::map<std::string, std::string> sortedView(store_.begin(), store_.end());

        std::cout << "--- " << sortedView.size() << " record(s) ---\n";
        for (const auto& [key, value] : sortedView)
        {
            std::cout << "  " << key << " -> " << truncateForDisplay(value) << "\n";
        }
    }

    size_t count() const
    {
        return store_.size();
    }

private:

    static std::string truncateForDisplay(const std::string& value)
    {
        constexpr size_t maxDisplayLen = 60;
        if (value.size() <= maxDisplayLen)
        {
            return value;
        }
        return value.substr(0, maxDisplayLen) + "... [" + std::to_string(value.size()) + " chars total]";
    }

    std::unordered_map<std::string, std::string> store_;
};


struct ParsedCommand
{
    std::string verb;
    std::string key;
    std::string value; // may be empty depending on verb
};

std::string toUpper(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::toupper(c); });
    return s;
}

std::string trim(const std::string& s)
{
    const char* whitespace = " \t\r\n";
    size_t start = s.find_first_not_of(whitespace);
    if (start == std::string::npos)
    {
        return "";
    }
    size_t end = s.find_last_not_of(whitespace);
    return s.substr(start, end - start + 1);
}

// Parses a raw input line into verb
// CREATE/UPDATE take the remainder of the line as the value, so payloads
// can contain spaces (e.g. CREATE note1 this is a whole sentence).
ParsedCommand parseLine(const std::string& line)
{
    std::istringstream iss(line);
    ParsedCommand cmd;

    iss >> cmd.verb;
    cmd.verb = toUpper(cmd.verb);

    iss >> cmd.key;

    std::string rest;
    std::getline(iss, rest);
    cmd.value = trim(rest);

    return cmd;
}

void printHelp()
{
    std::cout <<
        "Commands:\n"
        "  CREATE <key> <value...>   Insert a new record (fails if key exists)\n"
        "  READ <key>                Retrieve a record's value\n"
        "  UPDATE <key> <value...>   Overwrite an existing record's value\n"
        "  DELETE <key>              Remove a record\n"
        "  LIST                      Show all records (sorted by key)\n"
        "  COUNT                     Show number of records\n"
        "  HELP                      Show this message\n"
        "  EXIT / QUIT               Exit the program\n";
}

int main()
{
    KeyValueStore db;

    std::cout << "=== In-Memory Key-Value Database ===\n";
    std::cout << "Type HELP for a list of commands.\n\n";

    std::string line;
    while (true)
    {
        std::cout << "kvdb> ";
        if (!std::getline(std::cin, line))
        {
           
            std::cout << "\nGoodbye.\n";
            break;
        }

        line = trim(line);
        if (line.empty())
        {
            continue;
        }

        try
        {
            ParsedCommand cmd = parseLine(line);

            if (cmd.verb == "CREATE")
            {
                if (cmd.key.empty())
                {
                    throw InvalidCommandException("CREATE requires a key");
                }
                if (cmd.value.empty())
                {
                    throw InvalidCommandException("CREATE requires a value");
                }
                db.create(cmd.key, cmd.value);
                std::cout << "OK: created '" << cmd.key << "'\n";
            }
            else if (cmd.verb == "READ")
            {
                if (cmd.key.empty())
                {
                    throw InvalidCommandException("READ requires a key");
                }
                std::cout << db.read(cmd.key) << "\n";
            }
            else if (cmd.verb == "UPDATE")
            {
                if (cmd.key.empty())
                {
                    throw InvalidCommandException("UPDATE requires a key");
                }
                if (cmd.value.empty())
                {
                    throw InvalidCommandException("UPDATE requires a new value");
                }
                db.update(cmd.key, cmd.value);
                std::cout << "OK: updated '" << cmd.key << "'\n";
            }
            else if (cmd.verb == "DELETE")
            {
                if (cmd.key.empty())
                {
                    throw InvalidCommandException("DELETE requires a key");
                }
                db.remove(cmd.key);
                std::cout << "OK: deleted '" << cmd.key << "'\n";
            }
            else if (cmd.verb == "LIST")
            {
                db.listAll();
            }
            else if (cmd.verb == "COUNT")
            {
                std::cout << db.count() << " record(s)\n";
            }
            else if (cmd.verb == "HELP")
            {
                printHelp();
            }
            else if (cmd.verb == "EXIT" || cmd.verb == "QUIT")
            {
                std::cout << "Goodbye.\n";
                break;
            }
            else
            {
                throw InvalidCommandException("unknown command '" + cmd.verb + "' (type HELP)");
            }
        }
        catch (const std::exception& ex)
        {
            
            std::cout << "ERROR: " << ex.what() << "\n";
        }
    }

    return 0;
}
