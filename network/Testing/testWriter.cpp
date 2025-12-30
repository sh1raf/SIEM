#include <iostream>
#include <string>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <chrono>
#include <cstring>

using namespace std;

void parseArguments(int argc, char* argv[], string& host, int& port, string& databaseName)
{
    for (int i = 1; i < argc; i++)
    {
        string arg = argv[i];
        if (i + 1 < argc)
        {
            if (arg == "--host")
            {
                host = argv[++i];
            }
            else if (arg == "--port")
            {
                port = stoi(argv[++i]);
            }
            else if (arg == "--database")
            {
                databaseName = argv[++i];
            }
        }
    }
}

int main(int argc, char *argv[])
{
    int port = 8080;
    string databaseName = "myDatabase";
    string host = "localhost";

    parseArguments(argc, argv, host, port, databaseName);
    
    int clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (clientSocket < 0) 
    {
        cout << "Error creating socket" << endl;
        return -1;
    }

    try
    {
        sockaddr_in serverAddress;
        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = htons(port);
        
        if (host == "localhost") 
        {
            serverAddress.sin_addr.s_addr = inet_addr("127.0.0.1");
        } 
        else 
        {
            serverAddress.sin_addr.s_addr = inet_addr(host.c_str());
        }
        
        cout << "Connecting to " << host << ":" << port << "..." << endl;
        
        if (connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0)
        {
            cout << "Error connecting to server" << endl;
            close(clientSocket);
            return -1;
        }

        cout << "Connected to " << host << ":" << port << " successful" << endl;

        send(clientSocket, databaseName.c_str(), databaseName.length(), 0);
    }
    catch(...)
    {

    }

    this_thread::sleep_for(chrono::milliseconds(1000));

    char buffer[4096];
    for(int i = 0; i < 100; i++)
    {
        string req = "INSERT testing {\"salary\": " + to_string(i) + " }\n";
        send(clientSocket, req.c_str(), req.length(), 0);
        memset(buffer, 0, sizeof(buffer));
        recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        cout << buffer << endl;
        this_thread::sleep_for(chrono::milliseconds(100));
    }
}