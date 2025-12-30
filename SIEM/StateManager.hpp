#ifndef STATEMANAGER_HPP
#define STATEMANAGER_HPP

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <mutex>
#include <cstdint>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class AgentMemento {
private:
    json stateData;
    
public:
    AgentMemento(const json& data) : stateData(data) {}
    
    json getState() const {
        return stateData;
    }
};

class StateManager {
private:
    static StateManager* instance;
    static std::mutex instanceMutex;
    
    std::string stateFile;
    std::map<std::string, int64_t> filePositions;
    std::map<std::string, int64_t> lastModified;
    std::mutex dataMutex;
    bool initialized;
    
    StateManager() : stateFile("/var/lib/siem-agent/state.json"), initialized(false) {
        // НЕ ЗАГРУЖАЕМ здесь - только инициализация
    }
    
    void initialize() {
        if (!initialized) {
            loadState();
            initialized = true;
        }
    }
    
public:
    static StateManager& getInstance() {
        std::lock_guard<std::mutex> lock(instanceMutex);
        if (!instance) {
            instance = new StateManager();
        }
        return *instance;
    }
    
    StateManager(const StateManager&) = delete;
    StateManager& operator=(const StateManager&) = delete;
    
    // Явная инициализация (вызывается после создания)
    void init() {
        std::lock_guard<std::mutex> lock(dataMutex);
        initialize();
    }
    
    AgentMemento saveToMemento() {
        std::lock_guard<std::mutex> lock(dataMutex);
        
        json state;
        state["file_positions"] = json::object();
        state["timestamps"] = json::object();
        
        for (const auto& [file, pos] : filePositions) {
            state["file_positions"][file] = pos;
        }
        
        for (const auto& [file, timestamp] : lastModified) {
            state["timestamps"][file] = timestamp;
        }
        
        return AgentMemento(state);
    }
    
    void restoreFromMemento(const AgentMemento& memento) {
        std::lock_guard<std::mutex> lock(dataMutex);
        
        json state = memento.getState();
        
        if (state.contains("file_positions")) {
            filePositions.clear();
            for (auto& [file, pos] : state["file_positions"].items()) {
                filePositions[file] = pos.get<int64_t>();
            }
        }
        
        if (state.contains("timestamps")) {
            lastModified.clear();
            for (auto& [file, timestamp] : state["timestamps"].items()) {
                lastModified[file] = timestamp.get<int64_t>();
            }
        }
    }
    
    void saveState() {
        std::lock_guard<std::mutex> lock(dataMutex);
        
        AgentMemento memento = saveToMemento();
        json state = memento.getState();
        
        std::string dir = stateFile.substr(0, stateFile.find_last_of('/'));
        std::string mkdirCmd = "mkdir -p " + dir;
        int result = system(mkdirCmd.c_str());
        (void)result;
        
        std::ofstream file(stateFile);
        if (file.is_open()) {
            file << state.dump(2);
            file.close();
        }
    }
    
    void loadState() {
        std::ifstream file(stateFile);
        if (file.is_open()) {
            try {
                json state;
                file >> state;
                AgentMemento memento(state);
                restoreFromMemento(memento);
            } catch (const json::exception& e) {
                // Игнорируем ошибки при загрузке
            }
            file.close();
        }
    }
    
    void setFilePosition(const std::string& filePath, std::streampos position) {
        std::lock_guard<std::mutex> lock(dataMutex);
        filePositions[filePath] = static_cast<int64_t>(position);
    }
    
    std::streampos getFilePosition(const std::string& filePath) {
        std::lock_guard<std::mutex> lock(dataMutex);
        auto it = filePositions.find(filePath);
        if (it != filePositions.end()) {
            return static_cast<std::streampos>(it->second);
        }
        return std::streampos(0);
    }
    
    void setLastModified(const std::string& filePath, time_t timestamp) {
        std::lock_guard<std::mutex> lock(dataMutex);
        lastModified[filePath] = static_cast<int64_t>(timestamp);
    }
    
    time_t getLastModified(const std::string& filePath) {
        std::lock_guard<std::mutex> lock(dataMutex);
        auto it = lastModified.find(filePath);
        if (it != lastModified.end()) {
            return static_cast<time_t>(it->second);
        }
        return 0;
    }
    
    std::vector<std::string> getTrackedFiles() {
        std::lock_guard<std::mutex> lock(dataMutex);
        std::vector<std::string> files;
        for (const auto& [file, _] : filePositions) {
            files.push_back(file);
        }
        return files;
    }
};

StateManager* StateManager::instance = nullptr;
std::mutex StateManager::instanceMutex;

#endif // STATEMANAGER_HPP