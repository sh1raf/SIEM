#include <iostream>
#include <csignal>
#include <string>
#include <thread>
#include <chrono>
#include <getopt.h>
#include "SIEMAgent.hpp"
#include "Daemonizer.hpp"
#include "newYear/tree.cpp"

using namespace std;

void signalHandler(int signal)
{
    cout << "\nReceived signal " << signal << ", shutting down..." << endl;
    exit(0);
}

void printUsage(const char* programName)
{
    cout << "Usage: " << programName << " [options] [config_file]" << endl;
    cout << "Options:" << endl;
    cout << "  -d, --daemon      Run as daemon" << endl;
    cout << "  -s, --systemd     Use systemd compatible mode" << endl;
    cout << "  -f, --foreground  Run in foreground (default)" << endl;
    cout << "  -h, --help        Show this help message" << endl;
}

int main(int argc, char* argv[])
{
    string configFilePath = "config.yaml";
    bool runAsDaemon = false;
    bool useSystemd = false;
    
    struct option longOptions[] = {
        {"daemon", no_argument, 0, 'd'},
        {"systemd", no_argument, 0, 's'},
        {"foreground", no_argument, 0, 'f'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };
    
    int option;
    while ((option = getopt_long(argc, argv, "dsfh", longOptions, NULL)) != -1)
    {
        switch (option)
        {
            case 'd':
                runAsDaemon = true;
                break;
            case 's':
                useSystemd = true;
                runAsDaemon = true;
                break;
            case 'f':
                runAsDaemon = false;
                break;
            case 'h':
                printUsage(argv[0]);
                return 0;
            default:
                printUsage(argv[0]);
                return 1;
        }
    }
    
    if (optind < argc)
    {
        configFilePath = argv[optind];
    }
    
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    try
    {
        if (runAsDaemon)
        {
            string strategyType = useSystemd ? "systemd" : "unix";
            Daemonizer daemonizer(strategyType);
            
            if (!daemonizer.daemonize())
            {
                cerr << "Failed to daemonize" << endl;
                return 1;
            }
            
            StateManager::getInstance().init();
        }
        
        SiemAgent agent(configFilePath);
        agent.start();
        
        while (true)
        {
            this_thread::sleep_for(chrono::seconds(1));
        }
    }
    catch (const exception& e)
    {
        cerr << "Error starting SIEM Agent: " << e.what() << endl;
        return 1;
    }
    
    return 0;
}