#ifndef DATABASESENDER_HPP
#define DATABASESENDER_HPP

#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <functional>
#include <memory>
#include "EventBuffer.hpp"
#include "SecurityEvent.hpp"
#include <nlohmann/json.hpp>

#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>

using json = nlohmann::json;

class DatabaseClient
{
private:
    int clientSocket;
    std::string host;
    int port;
    std::string databaseName;
    bool connected;
    
public:
    DatabaseClient(const std::string& host, int port, const std::string& databaseName)
        : host(host), port(port), databaseName(databaseName), connected(false), clientSocket(-1) {}
    
    ~DatabaseClient()
    {
        disconnect();
    }
    
    bool connect()
    {
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket < 0)
        {
            std::cerr << "Error creating socket" << std::endl;
            return false;
        }
        
        sockaddr_in serverAddress;
        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = htons(port);
        
        if (host == "localhost" || host == "127.0.0.1")
        {
            serverAddress.sin_addr.s_addr = inet_addr("127.0.0.1");
        }
        else
        {
            serverAddress.sin_addr.s_addr = inet_addr(host.c_str());
        }
        
        std::cout << "Connecting to " << host << ":" << port << "..." << std::endl;
        
        if (::connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0)
        {
            std::cerr << "Error connecting to server: " << strerror(errno) << std::endl;
            close(clientSocket);
            return false;
        }
        
        send(clientSocket, databaseName.c_str(), databaseName.length(), 0);
        
        char welcomeBuffer[1024];
        int received = recv(clientSocket, welcomeBuffer, sizeof(welcomeBuffer) - 1, 0);
        if (received > 0)
        {
            welcomeBuffer[received] = '\0';
            std::cout << "Server: " << welcomeBuffer;
        }
        
        connected = true;
        return true;
    }
    
    void disconnect()
    {
        if (clientSocket >= 0)
        {
            close(clientSocket);
            clientSocket = -1;
        }
        connected = false;
    }
    
    bool isConnected() const
    {
        return connected;
    }
    
    std::string sendCommand(const std::string& command, int timeoutSec = 10)
    {
        if (!connected && !connect())
        {
            return "CONNECTION_ERROR";
        }
        
        std::string commandWithNewline = command + "\n";
        int sent = send(clientSocket, commandWithNewline.c_str(), commandWithNewline.length(), 0);
        if (sent <= 0)
        {
            connected = false;
            return "SEND_ERROR";
        }
        
        struct timeval timeout;
        timeout.tv_sec = timeoutSec;
        timeout.tv_usec = 0;
        setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        
        char buffer[4096];
        int received = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        
        if (received > 0)
        {
            buffer[received] = '\0';
            return std::string(buffer);
        }
        else if (received == 0)
        {
            connected = false;
            return "SERVER_DISCONNECTED";
        }
        else
        {
            connected = false;
            return "TIMEOUT_OR_ERROR";
        }
    }
    
    bool reconnect()
    {
        disconnect();
        return connect();
    }
};

class DatabaseSender
{
private:
    std::string host;
    int port;
    std::string databaseName;
    std::string agentId;
    EventBuffer& buffer;
    std::unique_ptr<DatabaseClient> dbClient;
    std::mutex sendMutex;
    
public:
    DatabaseSender(const std::string& host, int port, const std::string& agentId, 
                   EventBuffer& buffer, const std::string& databaseName = "security_db")
        : host(host), port(port), agentId(agentId), buffer(buffer), 
          databaseName(databaseName), dbClient(nullptr)
    {
        dbClient.reset(new DatabaseClient(host, port, databaseName));
    }
    
    bool connectToDatabase()
    {
        std::lock_guard<std::mutex> lock(sendMutex);
        return dbClient->connect();
    }
    
    void sendBatch(size_t batchSize)
    {
        std::lock_guard<std::mutex> lock(sendMutex);
        
        auto batch = buffer.getBatch(batchSize);
        
        if (batch.empty())
        {
            return;
        }
        
        // Создаем массив JSON объектов событий
        json eventsArray = json::array();
        for (const auto& event : batch)
        {
            json eventJson;
            
            // Извлекаем данные из SecurityEvent
            eventJson["timestamp"] = event.getTimestamp();
            eventJson["hostname"] = event.getHostname();
            eventJson["source"] = event.getSource();
            eventJson["event_type"] = event.getEventType();
            eventJson["severity"] = event.getSeverity();
            eventJson["user"] = event.getUser();
            eventJson["process"] = event.getProcess();
            eventJson["command"] = event.getCommand();
            eventJson["raw_log"] = event.getRawLog();
            eventJson["extended_info"] = event.getExtendedInfo();
            
            eventsArray.push_back(eventJson);
        }
        
        // Создаем финальный JSON для отправки
        json message;
        message["agent_id"] = agentId;
        message["timestamp"] = getCurrentTimestamp();
        message["events"] = eventsArray;
        
        std::string jsonData = message.dump();

        std::string command = "INSERT security_events " + jsonData;
        
        std::cout << "Sending " << batch.size() << " events to database..." << std::endl;
        
        std::string response = dbClient->sendCommand(command);
        
        if (response == "CONNECTION_ERROR" || response == "SERVER_DISCONNECTED")
        {
            std::cout << "Attempting to reconnect..." << std::endl;
            if (dbClient->reconnect())
            {
                response = dbClient->sendCommand(command);
            }
        }
        
        if (response == "TIMEOUT_OR_ERROR" || response == "SEND_ERROR")
        {
            std::cerr << "Failed to send batch: " << response << std::endl;
            for (const auto& event : batch)
            {
                buffer.addEvent(event);
            }
        }
        else
        {
            std::cout << "Server response: " << response << std::endl;
            
            try
            {
                // Удаляем возможные символы новой строки из ответа
                std::string cleanedResponse = response;
                cleanedResponse.erase(std::remove(cleanedResponse.begin(), cleanedResponse.end(), '\n'), cleanedResponse.end());
                cleanedResponse.erase(std::remove(cleanedResponse.begin(), cleanedResponse.end(), '\r'), cleanedResponse.end());
                
                if (!cleanedResponse.empty())
                {
                    json jsonResponse = json::parse(cleanedResponse);
                    std::string status = jsonResponse.value("status", "unknown");
                    std::string messageText = jsonResponse.value("message", "");
                    
                    if (status == "success")
                    {
                        std::cout << "Successfully sent " << batch.size() << " events. Server: " << messageText << std::endl;
                    }
                    else
                    {
                        std::cerr << "Server returned error: " << messageText << std::endl;
                        for (const auto& event : batch)
                        {
                            buffer.addEvent(event);
                        }
                    }
                }
            }
            catch (const json::parse_error& e)
            {
                std::cout << "Raw server response: " << response << std::endl;
                std::cout << "JSON parse error: " << e.what() << std::endl;
                
                // Проверяем, не является ли ответ простым текстом успеха
                if (response.find("Document inserted successfully") != std::string::npos ||
                    response.find("success") != std::string::npos)
                {
                    std::cout << "Events sent successfully" << std::endl;
                }
                else
                {
                    std::cerr << "Failed to parse server response" << std::endl;
                    for (const auto& event : batch)
                    {
                        buffer.addEvent(event);
                    }
                }
            }
        }
    }
    
    void startSending(int intervalSeconds, size_t batchSize)
    {
        if (!connectToDatabase())
        {
            std::cerr << "Failed to connect to database initially. Retrying in background..." << std::endl;
        }
        
        while (true)
        {
            std::this_thread::sleep_for(std::chrono::seconds(intervalSeconds));
            
            if (buffer.size() > 0)
            {
                try
                {
                    sendBatch(batchSize);
                }
                catch (const std::exception& e)
                {
                    std::cerr << "Error sending batch: " << e.what() << std::endl;
                }
            }
        }
    }
    
private:
    std::string getCurrentTimestamp()
    {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&time), "%Y-%m-%dT%H:%M:%S");
        return ss.str();
    }
};

#endif