#ifndef EVENT_BUFFER_HPP
#define EVENT_BUFFER_HPP

#include <vector>
#include <mutex>
#include <algorithm>
#include "SecurityEvent.hpp"

using namespace std;

class EventBuffer
{
private:
    vector<SecurityEvent> events;
    mutex bufferMutex;
    size_t maxSize;

public:
    EventBuffer(size_t size = 1000) : maxSize(size) {}
    
    void addEvent(const SecurityEvent& event)
    {
        lock_guard<mutex> lock(bufferMutex);
        
        if (events.size() >= maxSize)
        {
            events.erase(events.begin());
        }
        
        events.push_back(event);
    }
    
    vector<SecurityEvent> getBatch(size_t batchSize)
    {
        lock_guard<mutex> lock(bufferMutex);
        
        size_t count = min(batchSize, events.size());
        vector<SecurityEvent> batch(events.begin(), events.begin() + count);
        events.erase(events.begin(), events.begin() + count);
        
        return batch;
    }
    
    size_t size() const
    {
        return events.size();
    }
};

#endif