#pragma once

#include <string>
#include <memory>
#include <nlohmann/json.hpp>
#include "SecurityEvent.hpp"

using namespace std;
using json = nlohmann::json;

class SecurityEventBuilder
{
private:
    unique_ptr<SecurityEvent> event;
    
public:
    SecurityEventBuilder()
    {
        event.reset(new SecurityEvent());
    }
    
    SecurityEventBuilder& setTimestamp(const string& value)
    {
        event->setTimestamp(value);
        return *this;
    }
    
    SecurityEventBuilder& setHostname(const string& value)
    {
        event->setHostname(value);
        return *this;
    }
    
    SecurityEventBuilder& setSource(const string& value)
    {
        event->setSource(value);
        return *this;
    }
    
    SecurityEventBuilder& setEventType(const string& value)
    {
        event->setEventType(value);
        return *this;
    }
    
    SecurityEventBuilder& setSeverity(const string& value)
    {
        event->setSeverity(value);
        return *this;
    }
    
    SecurityEventBuilder& setUser(const string& value)
    {
        event->setUser(value);
        return *this;
    }
    
    SecurityEventBuilder& setProcess(const string& value)
    {
        event->setProcess(value);
        return *this;
    }
    
    SecurityEventBuilder& setCommand(const string& value)
    {
        event->setCommand(value);
        return *this;
    }
    
    SecurityEventBuilder& setRawLog(const string& value)
    {
        event->setRawLog(value);
        return *this;
    }
    
    SecurityEventBuilder& setExtendedInfo(const string& jsonStr)
    {
        event->setExtendedInfo(jsonStr);
        return *this;
    }
    
    SecurityEventBuilder& setExtendedInfo(const json& value)
    {
        event->setExtendedInfo(value);
        return *this;
    }
    
    SecurityEventBuilder& setField(const string& key, const string& value)
    {
        event->setField(key, value);
        return *this;
    }
    
    SecurityEvent build()
    {
        return move(*event);
    }
    
    static SecurityEvent createEvent(
        const string& source,
        const string& eventType,
        const string& severity,
        const string& rawLog = "",
        const string& user = "",
        const string& process = "",
        const string& command = "")
    {
        SecurityEventBuilder builder;
        builder.setSource(source)
               .setEventType(eventType)
               .setSeverity(severity)
               .setRawLog(rawLog)
               .setUser(user)
               .setProcess(process)
               .setCommand(command);
        
        return builder.build();
    }
};