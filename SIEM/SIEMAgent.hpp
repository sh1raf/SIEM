#ifndef SIEM_AGENT_HPP
#define SIEM_AGENT_HPP

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <memory>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>
#include "LogMonitor.hpp"
#include "LogParser.hpp"
#include "EventBuffer.hpp"
#include "DatabaseSender.hpp"

using namespace std;

class SiemAgent
{
private:
    FileMonitor fileMonitor;
    shared_ptr<LogParser> logParser;
    EventBuffer eventBuffer;
    unique_ptr<DatabaseSender> databaseSender;
    thread monitoringThread;
    thread sendingThread;
    
    string agentId;
    string databaseHost;
    string databaseName;
    int databasePort;
    int sendInterval;
    size_t batchSize;

public:
    SiemAgent(const string& configFilePath)
    {
        loadConfiguration(configFilePath);
        initializeComponents();
    }
    
    ~SiemAgent()
    {
        stop();
    }
    
    void start()
    {
        cout << "Starting SIEM Agent: " << agentId << endl;
        cout << "Target database: " << databaseHost << ":" << databasePort << endl;
        
        monitoringThread = thread([this]()
        {
            fileMonitor.startMonitoring();
        });
        
        sendingThread = thread([this]()
        {
            databaseSender->startSending(sendInterval, batchSize);
        });
    }
    
    void stop()
    {
        if (monitoringThread.joinable())
        {
            pthread_cancel(monitoringThread.native_handle());
            monitoringThread.join();
        }
        
        if (sendingThread.joinable())
        {
            pthread_cancel(sendingThread.native_handle());
            sendingThread.join();
        }
        
        cout << "SIEM Agent stopped" << endl;
    }

private:
    void loadConfiguration(const string& configFilePath)
    {
        ifstream configFile(configFilePath);
        if (!configFile.is_open())
        {
            cerr << "Warning: Cannot open config file: " << configFilePath << endl;
            loadDefaultConfiguration();
            return;
        }
        
        string line;
        while (getline(configFile, line))
        {
            if (line.empty() || line[0] == '#')
            {
                continue;
            }
            
            size_t delimiterPos = line.find(':');
            if (delimiterPos != string::npos)
            {
                string key = line.substr(0, delimiterPos);
                string value = line.substr(delimiterPos + 1);
                
                trimString(key);
                trimString(value);
                
                parseConfigurationParameter(key, value);
            }
        }
        
        configFile.close();
    }
    
    void loadDefaultConfiguration()
    {
        agentId = "siem-agent-01";
        databaseHost = "127.0.0.1";
        databasePort = 8080;
        databaseName = "security_db";
        sendInterval = 30;
        batchSize = 100;
    }
    
    void parseConfigurationParameter(const string& key, const string& value)
    {
        if (key == "agent_id")
        {
            agentId = value;
        }
        else if (key == "db_host")
        {
            databaseHost = value;
        }
        else if (key == "db_port")
        {
            databasePort = stoi(value);
        }
        else if (key == "db_name")
        {
            databaseName = value;
        }
        else if (key == "send_interval")
        {
            sendInterval = stoi(value);
        }
        else if (key == "batch_size")
        {
            batchSize = stoull(value);
        }
    }
    
    void initializeComponents()
    {
        logParser.reset(new LogParser([this](const SecurityEvent& event)
        {
            eventBuffer.addEvent(event);
        }));
        
        fileMonitor.addObserver(logParser);
        
        addLogFilesToMonitor();
        addShellHistoryToMonitor();
        
        databaseSender.reset(new DatabaseSender(
            databaseHost, 
            databasePort, 
            agentId, 
            eventBuffer, 
            databaseName
        ));
    }
    
    void addLogFilesToMonitor()
    {
        const vector<string> logFiles = 
        {
            "/var/log/audit/audit.log",
            "/var/log/auth.log",
            "/var/log/syslog",
            "/var/log/kern.log"
        };
        
        for (const auto& filePath : logFiles)
        {
            if (isFileAccessible(filePath))
            {
                fileMonitor.watchFile(filePath);
            }
        }
    }
    
    void addShellHistoryToMonitor()
    {
        struct passwd* pw;
        setpwent(); // Начинаем чтение с начала файла passwd
        
        while ((pw = getpwent()) != NULL)
        {
            string homeDir = pw->pw_dir;
            if (!homeDir.empty())
            {
                string bashHistoryPath = homeDir + "/.bash_history";
                string zshHistoryPath = homeDir + "/.zsh_history";
                
                if (isFileAccessible(bashHistoryPath))
                {
                    cout << "Monitoring bash history: " << bashHistoryPath << endl;
                    fileMonitor.watchFile(bashHistoryPath);
                }
                
                if (isFileAccessible(zshHistoryPath))
                {
                    cout << "Monitoring zsh history: " << zshHistoryPath << endl;
                    fileMonitor.watchFile(zshHistoryPath);
                }
            }
        }
        
        endpwent(); // Заканчиваем чтение

        const char* homeDirectory = getenv("HOME");
        if (homeDirectory)
        {
            string bashHistoryPath = string(homeDirectory) + "/.bash_history";
            string zshHistoryPath = string(homeDirectory) + "/.zsh_history";
            
            if (isFileAccessible(bashHistoryPath))
            {
                cout << "Monitoring current user bash history: " << bashHistoryPath << endl;
                fileMonitor.watchFile(bashHistoryPath);
            }
            
            if (isFileAccessible(zshHistoryPath))
            {
                cout << "Monitoring current user zsh history: " << zshHistoryPath << endl;
                fileMonitor.watchFile(zshHistoryPath);
            }
        }
    }
    
    bool isFileAccessible(const string& filePath)
    {
        struct stat fileStat;
        
        if (stat(filePath.c_str(), &fileStat) < 0)
        {
            return false;
        }
        
        if (!S_ISREG(fileStat.st_mode))
        {
            return false;
        }
        
        if (access(filePath.c_str(), R_OK) < 0 && geteuid() != 0)
        {
            return false;
        }
        
        return true;
    }
    
    void trimString(string& str)
    {
        size_t start = str.find_first_not_of(" \t");
        if (start == string::npos)
        {
            str.clear();
            return;
        }
        
        size_t end = str.find_last_not_of(" \t");
        str = str.substr(start, end - start + 1);
    }
};

#endif