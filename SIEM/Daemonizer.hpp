#ifndef DAEMONIZER_HPP
#define DAEMONIZER_HPP

#include <iostream>
#include <string>
#include <fstream>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <cstdlib>
#include <signal.h>
#include <fcntl.h>
#include "StateManager.hpp"

using namespace std;

class IDaemonStrategy
{
public:
    virtual ~IDaemonStrategy() = default;
    virtual bool daemonize() = 0;
    virtual bool createPidFile(const string& pidFile) = 0;
    virtual bool cleanup() = 0;
};

class UnixDaemonStrategy : public IDaemonStrategy
{
public:
    bool daemonize() override
    {
        cout << "Starting Unix daemonization..." << endl;
        
        pid_t pid = fork();
        if (pid < 0)
        {
            cerr << "First fork failed" << endl;
            return false;
        }
        
        if (pid > 0)
        {
            exit(0);
        }
        
        if (setsid() < 0)
        {
            cerr << "Failed to create new session" << endl;
            return false;
        }
        
        pid = fork();
        if (pid < 0)
        {
            cerr << "Second fork failed" << endl;
            return false;
        }
        
        if (pid > 0)
        {
            exit(0);
        }
        
        umask(0);
        
        if (chdir("/") < 0)
        {
            cerr << "Failed to change directory to /" << endl;
            return false;
        }
        
        close(STDIN_FILENO);
        close(STDOUT_FILENO);
        close(STDERR_FILENO);
        
        int nullfd = open("/dev/null", O_RDWR);
        if (nullfd != -1)
        {
            dup2(nullfd, STDIN_FILENO);
            dup2(nullfd, STDOUT_FILENO);
            dup2(nullfd, STDERR_FILENO);
            if (nullfd > STDERR_FILENO)
            {
                close(nullfd);
            }
        }
        
        cout << "Daemon started successfully (PID: " << getpid() << ")" << endl;
        return true;
    }
    
    bool createPidFile(const string& pidFile) override
    {
        ofstream file(pidFile);
        if (file.is_open())
        {
            file << getpid() << endl;
            file.close();
            cout << "PID file created: " << pidFile << endl;
            return true;
        }
        cerr << "Failed to create PID file" << endl;
        return false;
    }
    
    bool cleanup() override
    {
        remove("/var/run/siem-agent.pid");
        return true;
    }
};

class SystemdDaemonStrategy : public IDaemonStrategy
{
public:
    bool daemonize() override
    {
        cout << "Starting Systemd-compatible daemon..." << endl;
        
        pid_t pid = fork();
        if (pid < 0)
        {
            cerr << "Fork failed" << endl;
            return false;
        }
        
        if (pid > 0)
        {
            exit(0);
        }
        
        setsid();
        
        cout << "SIEM Agent started under Systemd (PID: " << getpid() << ")" << endl;
        return true;
    }
    
    bool createPidFile(const string& pidFile) override
    {
        return true;
    }
    
    bool cleanup() override
    {
        return true;
    }
};

class Daemonizer
{
private:
    unique_ptr<IDaemonStrategy> strategy;
    string pidFile;
    
public:
    Daemonizer(const string& strategyType = "unix") 
        : pidFile("/var/run/siem-agent.pid")
    {
        if (strategyType == "systemd")
        {
            strategy.reset(new SystemdDaemonStrategy());
        }
        else
        {
            strategy.reset(new UnixDaemonStrategy());
        }
    }
    
    bool daemonize()
    {
        if (!strategy)
        {
            cerr << "No strategy selected" << endl;
            return false;
        }
        
        if (isAlreadyRunning())
        {
            cerr << "SIEM Agent is already running" << endl;
            return false;
        }
        
        if (!strategy->daemonize())
        {
            return false;
        }
        
        if (!strategy->createPidFile(pidFile))
        {
            return false;
        }
        
        setupSignalHandlers();
        
        return true;
    }
    
    void cleanup()
    {
        if (strategy)
        {
            strategy->cleanup();
        }
    }
    
private:
    bool isAlreadyRunning()
    {
        ifstream file(pidFile);
        if (!file.is_open())
        {
            return false;
        }
        
        pid_t oldPid;
        file >> oldPid;
        file.close();
        
        if (kill(oldPid, 0) == 0)
        {
            return true;
        }
        
        remove(pidFile.c_str());
        return false;
    }
    
    void setupSignalHandlers()
    {
        signal(SIGTERM, signalHandler);
        signal(SIGINT, signalHandler);
        signal(SIGHUP, signalHandler);
    }
    
    static void signalHandler(int sig)
    {
        string sigName;
        switch(sig)
        {
            case SIGTERM: sigName = "SIGTERM"; break;
            case SIGINT: sigName = "SIGINT"; break;
            case SIGHUP: sigName = "SIGHUP"; break;
            default: sigName = "UNKNOWN";
        }
        
        StateManager::getInstance().saveState();
        
        cout << "Received signal " << sigName << ", shutting down..." << endl;
        exit(0);
    }
};

#endif