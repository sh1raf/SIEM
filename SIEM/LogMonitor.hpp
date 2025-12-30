#ifndef LOG_MONITOR_HPP
#define LOG_MONITOR_HPP

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <thread>
#include <chrono>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include "ILogObserver.hpp"

using namespace std;

class FileMonitor : public ILogObserver
{
private:
    int inotifyFileDescriptor;
    map<int, string> watchDescriptors;
    vector<shared_ptr<ILogObserver>> observers;
    map<string, streampos> filePositions;
    bool isRunning;

public:
    FileMonitor() : inotifyFileDescriptor(-1), isRunning(false)
    {
        inotifyFileDescriptor = inotify_init1(IN_NONBLOCK);
        if (inotifyFileDescriptor < 0)
        {
            throw runtime_error("Failed to initialize inotify");
        }
    }
    
    ~FileMonitor()
    {
        stopMonitoring();
        if (inotifyFileDescriptor >= 0)
        {
            close(inotifyFileDescriptor);
        }
    }
    
    void addObserver(shared_ptr<ILogObserver> observer)
    {
        observers.push_back(observer);
    }
    
    void watchFile(const string& filePath)
    {
        struct stat fileStat;
        if (stat(filePath.c_str(), &fileStat) < 0)
        {
            return;
        }
        
        if (!S_ISREG(fileStat.st_mode))
        {
            return;
        }
        
        int watchDescriptor = inotify_add_watch(
            inotifyFileDescriptor, 
            filePath.c_str(), 
            IN_MODIFY | IN_MOVE_SELF | IN_DELETE_SELF
        );
        
        if (watchDescriptor < 0)
        {
            return;
        }
        
        watchDescriptors[watchDescriptor] = filePath;
        filePositions[filePath] = 0;
    }
    
    void startMonitoring()
    {
        if (isRunning)
        {
            return;
        }
        
        isRunning = true;
        
        while (isRunning)
        {
            char buffer[4096];
            int bytesRead = read(inotifyFileDescriptor, buffer, sizeof(buffer));
            
            if (bytesRead > 0)
            {
                processEvents(buffer, bytesRead);
            }
            
            this_thread::sleep_for(chrono::milliseconds(100));
        }
    }
    
    void stopMonitoring()
    {
        isRunning = false;
    }
    
    void onLogUpdate(const string& source, const string& logLine) override
    {
    }
    
    void onFileRotated(const string& filePath) override
    {
    }
    
    int getWatchedFilesCount() const
    {
        return watchDescriptors.size();
    }

private:
    void processEvents(char* buffer, int length)
    {
        int offset = 0;
        while (offset < length)
        {
            struct inotify_event* event = (struct inotify_event*)&buffer[offset];
            
            if (watchDescriptors.find(event->wd) != watchDescriptors.end())
            {
                string filePath = watchDescriptors[event->wd];
                
                if (event->mask & IN_MODIFY)
                {
                    handleFileModification(filePath);
                }
                else if (event->mask & (IN_MOVE_SELF | IN_DELETE_SELF))
                {
                    handleFileRotation(filePath);
                }
            }
            
            offset += sizeof(struct inotify_event) + event->len;
        }
    }
    
    void handleFileModification(const string& filePath)
    {
        ifstream file(filePath);
        if (!file.is_open())
        {
            return;
        }
        
        streampos savedPosition = filePositions[filePath];
        file.seekg(savedPosition);
        
        string line;
        
        while (getline(file, line))
        {
            if (!line.empty())
            {
                notifyObservers(filePath, line);
            }
        }
        
        filePositions[filePath] = file.tellg();
        file.close();
    }
    
    void handleFileRotation(const string& filePath)
    {
        for (auto it = watchDescriptors.begin(); it != watchDescriptors.end(); ++it)
        {
            if (it->second == filePath)
            {
                inotify_rm_watch(inotifyFileDescriptor, it->first);
                watchDescriptors.erase(it);
                break;
            }
        }
        
        filePositions.erase(filePath);
        
        this_thread::sleep_for(chrono::milliseconds(500));
        watchFile(filePath);
    }
    
    void notifyObservers(const string& filePath, const string& logLine)
    {
        string source = determineSourceFromPath(filePath);
        for (auto& observer : observers)
        {
            observer->onLogUpdate(source, logLine);
        }
    }
    
    string determineSourceFromPath(const string& filePath)
    {
        if (filePath.find("audit.log") != string::npos)
        {
            return "auditd";
        }
        if (filePath.find("syslog") != string::npos)
        {
            return "syslog";
        }
        if (filePath.find("auth.log") != string::npos)
        {
            return "auth";
        }
        if (filePath.find(".bash_history") != string::npos)
        {
            return "bash_history";
        }
        
        return "unknown";
    }
};

#endif