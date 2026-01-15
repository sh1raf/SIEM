#pragma once

#include <string>
#include <memory>
#include <nlohmann/json.hpp>
#include <ctime>
#include <chrono>
#include <random>
#include <sstream>
#include <iomanip>

using namespace std;
using json = nlohmann::json;

class SecurityEvent
{
private:
    json data;
    string id;
    
    string generateEventId()
    {
        // Generate unique event ID using timestamp + random component
        auto now = chrono::system_clock::now();
        auto timestamp = chrono::duration_cast<chrono::microseconds>(now.time_since_epoch()).count();
        
        // Add random component for uniqueness
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(1000, 9999);
        int randomPart = dis(gen);
        
        stringstream ss;
        ss << "event_" << timestamp << "_" << randomPart;
        return ss.str();
    }
    
public:
    SecurityEvent()
    {
        id = generateEventId();
        data = {
            {"_id", id},
            {"timestamp", ""},
            {"hostname", ""},
            {"source", ""},
            {"event_type", ""},
            {"severity", ""},
            {"user", ""},
            {"process", ""},
            {"command", ""},
            {"raw_log", ""},
            {"extended_info", json::object()}
        };
    }
    
    SecurityEvent& setTimestamp(const string& value)
    {
        data["timestamp"] = value;
        return *this;
    }
    
    SecurityEvent& setHostname(const string& value)
    {
        data["hostname"] = value;
        return *this;
    }
    
    SecurityEvent& setSource(const string& value)
    {
        data["source"] = value;
        return *this;
    }
    
    SecurityEvent& setEventType(const string& value)
    {
        data["event_type"] = value;
        return *this;
    }
    
    SecurityEvent& setSeverity(const string& value)
    {
        data["severity"] = value;
        return *this;
    }
    
    SecurityEvent& setUser(const string& value)
    {
        data["user"] = value;
        return *this;
    }
    
    SecurityEvent& setProcess(const string& value)
    {
        data["process"] = value;
        return *this;
    }
    
    SecurityEvent& setCommand(const string& value)
    {
        data["command"] = value;
        return *this;
    }
    
    SecurityEvent& setRawLog(const string& value)
    {
        data["raw_log"] = value;
        return *this;
    }
    
    SecurityEvent& setExtendedInfo(const string& jsonStr)
    {
        try
        {
            data["extended_info"] = json::parse(jsonStr);
        }
        catch (const json::parse_error&)
        {
            data["extended_info"] = jsonStr;
        }
        return *this;
    }
    
    SecurityEvent& setExtendedInfo(const json& value)
    {
        data["extended_info"] = value;
        return *this;
    }
    
    string getTimestamp() const
    {
        return data.value("timestamp", "");
    }
    
    string getHostname() const
    {
        return data.value("hostname", "");
    }
    
    string getSource() const
    {
        return data.value("source", "");
    }
    
    string getEventType() const
    {
        return data.value("event_type", "");
    }
    
    string getSeverity() const
    {
        return data.value("severity", "");
    }
    
    string getUser() const
    {
        return data.value("user", "");
    }
    
    string getProcess() const
    {
        return data.value("process", "");
    }
    
    string getCommand() const
    {
        return data.value("command", "");
    }
    
    string getRawLog() const
    {
        return data.value("raw_log", "");
    }
    
    json getExtendedInfo() const
    {
        return data.value("extended_info", json::object());
    }
    
    string getId() const
    {
        return id;
    }
    
    void setField(const string& key, const string& value)
    {
        data[key] = value;
    }
    
    template<typename T>
    T getField(const string& key, const T& defaultValue = T()) const
    {
        return data.value(key, defaultValue);
    }
    
    bool hasField(const string& key) const
    {
        return data.contains(key);
    }
    
    json toJson() const
    {
        return data;
    }
    
    string toString() const
    {
        return data.dump();
    }
    
    bool isValid() const
    {
        return !getTimestamp().empty() && !getEventType().empty() && !getSource().empty();
    }
    
    void clear()
    {
        data.clear();
        id = generateEventId();
        data = {
            {"_id", id},
            {"timestamp", ""},
            {"hostname", ""},
            {"source", ""},
            {"event_type", ""},
            {"severity", ""},
            {"user", ""},
            {"process", ""},
            {"command", ""},
            {"raw_log", ""},
            {"extended_info", json::object()}
        };
    }
    
    bool operator==(const SecurityEvent& other) const
    {
        return data == other.data;
    }
    
    bool operator!=(const SecurityEvent& other) const
    {
        return !(*this == other);
    }
};