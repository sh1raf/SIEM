#ifndef LOG_PARSER_HPP
#define LOG_PARSER_HPP

#include <iostream>
#include <string>
#include <regex>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <functional>
#include <unistd.h>
#include <pwd.h>
#include <algorithm>
#include <vector>
#include <map>
#include "ILogObserver.hpp"
#include "SecurityEventBuilder.hpp"

using namespace std;
using json = nlohmann::json;

class LogParser : public ILogObserver
{
private:
    function<void(const SecurityEvent&)> eventCallback;
    map<string, string> userCache;

public:
    LogParser(function<void(const SecurityEvent&)> callback) : eventCallback(callback) {}
    
    void onLogUpdate(const string& source, const string& logLine) override
    {
        if (logLine.empty() || logLine.length() < 5) return;
        
        try {
            SecurityEvent event = parseLog(source, logLine);
            if (eventCallback && event.isValid())
            {
                eventCallback(event);
            }
        } catch (const exception& e) {
            cerr << "Error parsing log: " << e.what() << endl;
        }
    }
    
    void onFileRotated(const string& filePath) override
    {
        userCache.clear();
    }

private:
    SecurityEvent parseLog(const string& source, const string& logLine)
    {
        SecurityEventBuilder builder;
        
        // Устанавливаем базовые значения
        builder.setTimestamp(getCurrentTimestamp())
               .setHostname(getHostname())
               .setSource(source)
               .setRawLog(logLine)
               .setUser("unknown")
               .setProcess("")
               .setCommand("")
               .setEventType("unknown")
               .setSeverity("low");  // Минимум low для всех событий
        
        // 1. Сначала пробуем извлечь структурированные поля JSON-подобного формата
        map<string, string> fields = extractStructuredFields(logLine);
        
        // Если есть raw_log в структурированных полях, парсим его
        string rawLogContent = "";
        if (!fields["raw_log"].empty()) {
            rawLogContent = fields["raw_log"];
            // Убираем одинарные кавычки если есть
            if (rawLogContent.front() == '\'' && rawLogContent.back() == '\'') {
                rawLogContent = rawLogContent.substr(1, rawLogContent.length() - 2);
            }
            
            // Извлекаем hostname из structured fields если есть
            if (!fields["hostname"].empty()) {
                builder.setHostname(fields["hostname"]);
            }
            
            // Извлекаем source из structured fields если есть
            if (!fields["source"].empty()) {
                builder.setSource(fields["source"]);
            }
        } else {
            rawLogContent = logLine;
        }
        
        // 2. Парсим содержимое raw_log
        parseRawLogContent(builder, rawLogContent);
        
        return builder.build();
    }
    
    void parseRawLogContent(SecurityEventBuilder& builder, const string& rawLog)
    {
        if (rawLog.empty()) return;
        
        // Очищаем логи от Unicode и спецсимволов
        string cleanLog = cleanString(rawLog);
        
        // Ищем TYPE= в логе (регистронезависимо)
        string upperLog = cleanLog;
        transform(upperLog.begin(), upperLog.end(), upperLog.begin(), ::toupper);
        
        size_t typePos = upperLog.find("TYPE=");
        if (typePos == string::npos) {
            // Пробуем найти type= в нижнем регистре
            typePos = cleanLog.find("type=");
        }
        
        if (typePos != string::npos) {
            // Извлекаем значение TYPE
            size_t start = typePos + 5; // "TYPE=" или "type="
            size_t end = cleanLog.find_first_of(" \t\n\r", start);
            if (end == string::npos) end = cleanLog.length();
            
            string typeValue = cleanLog.substr(start, end - start);
            
            // Убираем возможные кавычки
            if (typeValue.front() == '"') typeValue = typeValue.substr(1);
            if (typeValue.back() == '"') typeValue.pop_back();
            
            // Определяем eventType из TYPE
            string eventType = mapAuditTypeToEventType(typeValue);
            builder.setEventType(eventType);
            
            // Определяем severity на основе типа
            string severity = determineSeverityFromType(typeValue);
            builder.setSeverity(severity);
        }
        
        // Извлекаем пользователя
        string user = extractUserFromLog(cleanLog);
        if (!user.empty() && user != "unknown") {
            builder.setUser(user);
        }
        
        // Извлекаем процесс
        string process = extractProcessFromLog(cleanLog);
        if (!process.empty()) {
            builder.setProcess(process);
        }
        
        // Извлекаем команду
        string command = extractCommandFromLog(cleanLog);
        if (!command.empty()) {
            builder.setCommand(command);
        }
    }
    
    map<string, string> extractStructuredFields(const string& logLine)
    {
        map<string, string> fields;
        
        // Простые регулярки для ключ: значение
        vector<pair<string, string>> patterns = {
            {"hostname:\\s*\"([^\"]+)\"", "hostname"},
            {"hostname:\\s*'([^']+)'", "hostname"},
            {"raw_log:\\s*'([^']+)'", "raw_log"},
            {"raw_log:\\s*\"([^\"]+)\"", "raw_log"},
            {"source:\\s*\"([^\"]+)\"", "source"},
            {"source:\\s*'([^']+)'", "source"}
        };
        
        for (const auto& [pattern, field] : patterns) {
            smatch match;
            regex re(pattern);
            if (regex_search(logLine, match, re) && match.size() > 1) {
                fields[field] = match[1];
            }
        }
        
        return fields;
    }
    
    string extractUserFromLog(const string& log)
    {
        // Приоритет 1: FSUID="username"
        smatch match;
        regex fsuidPattern("FSUID\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, fsuidPattern) && match.size() > 1) {
            string user = match[1];
            if (!user.empty() && user != "?" && user != "unset") {
                return user;
            }
        }
        
        // Приоритет 2: fsuid=1000 (числовой UID)
        regex fsuidNumPattern("fsuid\\s*=\\s*([0-9]+)", regex::icase);
        if (regex_search(log, match, fsuidNumPattern) && match.size() > 1) {
            return getUsernameFromUid(match[1]);
        }
        
        // Приоритет 3: EUID="username"
        regex euidPattern("EUID\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, euidPattern) && match.size() > 1) {
            string user = match[1];
            if (!user.empty() && user != "?" && user != "unset") {
                return user;
            }
        }
        
        // Приоритет 4: uid=1000
        regex uidPattern("uid\\s*=\\s*([0-9]+)", regex::icase);
        if (regex_search(log, match, uidPattern) && match.size() > 1) {
            return getUsernameFromUid(match[1]);
        }
        
        // Приоритет 5: GID="username"
        regex gidPattern("GID\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, gidPattern) && match.size() > 1) {
            string user = match[1];
            if (!user.empty() && user != "?" && user != "unset") {
                return user;
            }
        }
        
        // Приоритет 6: Ищем упоминания vboxuser
        if (log.find("vboxuser") != string::npos || log.find("Vboxuser") != string::npos) {
            return "vboxuser";
        }
        
        // Приоритет 7: Ищем упоминания root
        if (log.find("root") != string::npos || log.find("ROOT") != string::npos) {
            return "root";
        }
        
        return "unknown";
    }
    
    string extractProcessFromLog(const string& log)
    {
        // Приоритет 1: proctitle="..."
        smatch match;
        regex proctitlePattern("proctitle\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, proctitlePattern) && match.size() > 1) {
            string proctitle = match[1];
            // Извлекаем имя процесса из пути
            size_t lastSlash = proctitle.find_last_of("/");
            if (lastSlash != string::npos && lastSlash < proctitle.length() - 1) {
                return proctitle.substr(lastSlash + 1);
            }
            cout << proctitle;
            return proctitle;
        }
        
        // Приоритет 2: comm="..."
        regex commPattern("comm\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, commPattern) && match.size() > 1) {
            return match[1];
        }
        
        // Приоритет 3: profile="..."
        regex profilePattern("profile\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, profilePattern) && match.size() > 1) {
            return match[1];
        }
        
        // Приоритет 4: Ищем известные процессы в тексте
        vector<string> knownProcesses = {"firefox", "sudo", "bash", "sh", "ssh", "su", "snap"};
        for (const auto& proc : knownProcesses) {
            if (log.find(proc) != string::npos) {
                return proc;
            }
        }
        
        return "";
    }
    
    string extractCommandFromLog(const string& log)
    {
        // Извлекаем proctitle как команду
        smatch match;
        regex proctitlePattern("proctitle\\s*=\\s*\"([^\"]+)\"", regex::icase);
        if (regex_search(log, match, proctitlePattern) && match.size() > 1) {
            return match[1];
        }
        
        // Ищем операцию в AppArmor логах
        if (log.find("apparmor") != string::npos || log.find("AVC") != string::npos) {
            regex operationPattern("operation\\s*=\\s*\"([^\"]+)\"", regex::icase);
            if (regex_search(log, match, operationPattern) && match.size() > 1) {
                string op = match[1];

                return "AppArmor " + op;
            }
        }
        
        return "";
    }
    
    string mapAuditTypeToEventType(const string& auditType)
    {
        // Приводим к верхнему регистру для сравнения
        string upperType = auditType;
        transform(upperType.begin(), upperType.end(), upperType.begin(), ::toupper);
        
        static const map<string, string> typeMap = {
            {"PROCTITLE", "process_execution"},
            {"AVC", "apparmor_denial"},
            {"SYSCALL", "system_call"},
            {"USER_START", "user_session_start"},
            {"USER_END", "user_session_end"},
            {"USER_LOGIN", "user_login"},
            {"USER_LOGOUT", "user_logout"},
            {"USER_AUTH", "user_authentication"},
            {"USER_ACCT", "user_account_change"},
            {"CRED_REFR", "credential_refresh"},
            {"CRED_ACQ", "credential_acquisition"},
            {"EXECVE", "command_execution"},
            {"PATH", "file_access"},
            {"DAEMON_START", "daemon_start"},
            {"DAEMON_END", "daemon_end"},
            {"SERVICE_START", "service_start"},
            {"SERVICE_STOP", "service_stop"},
            {"CONFIG_CHANGE", "configuration_change"},
            {"NETFILTER_CFG", "firewall_change"}
        };
        
        auto it = typeMap.find(upperType);
        if (it != typeMap.end()) {
            return it->second;
        }
        
        // Если тип не найден, используем исходный с добавлением "audit_"
        return "audit_" + toLowerCase(auditType);
    }
    
    string determineSeverityFromType(const string& auditType)
    {
        string upperType = auditType;
        transform(upperType.begin(), upperType.end(), upperType.begin(), ::toupper);
        
        // Критические события
        if (upperType == "AVC" || upperType.find("DENIED") != string::npos) {
            return "high";
        }
        
        // Высокие события
        if (upperType == "USER_AUTH" || 
            upperType == "CRED_ACQ" ||
            upperType == "CONFIG_CHANGE" ||
            upperType == "NETFILTER_CFG") {
            return "high";
        }
        
        // Средние события
        if (upperType == "USER_LOGIN" ||
            upperType == "USER_LOGOUT" ||
            upperType == "USER_ACCT" ||
            upperType == "SYSCALL" ||
            upperType == "EXECVE") {
            return "medium";
        }
        
        // Низкие события
        if (upperType == "PROCTITLE" ||
            upperType == "PATH" ||
            upperType == "USER_START" ||
            upperType == "USER_END") {
            return "low";
        }
        
        // По умолчанию low (как минимум)
        return "low";
    }
    
    string cleanString(const string& str)
    {
        string result;
        for (char c : str) {
            // Убираем управляющие символы кроме пробелов и табуляции
            if (c >= 32 || c == '\t' || c == '\n') {
                // Заменяем Unicode escape sequences
                if (c == '\\' && str.find("\\u") != string::npos) {
                    continue;
                }
                result += c;
            }
        }
        
        // Убираем лишние пробелы
        result = regex_replace(result, regex("\\s+"), " ");
        return result;
    }
    
    string toLowerCase(const string& str)
    {
        string result = str;
        transform(result.begin(), result.end(), result.begin(), ::tolower);
        return result;
    }
    
    string getCurrentTimestamp()
    {
        auto now = chrono::system_clock::now();
        auto time = chrono::system_clock::to_time_t(now);
        stringstream stream;
        stream << put_time(localtime(&time), "%Y-%m-%dT%H:%M:%S");
        return stream.str();
    }
    
    string getHostname()
    {
        char hostname[256];
        if (gethostname(hostname, sizeof(hostname)) == 0) {
            return string(hostname);
        }
        return "unknown";
    }
    
    string getUsernameFromUid(const string& uidStr)
    {
        // Проверяем кэш
        if (userCache.find(uidStr) != userCache.end()) {
            return userCache[uidStr];
        }
        
        try {
            uid_t uid = stoi(uidStr);
            
            // Специальные UID
            if (uid == 0) {
                userCache[uidStr] = "root";
                return "root";
            }
            if (uid == 1000) {
                userCache[uidStr] = "vboxuser";
                return "vboxuser";
            }
            
            // Получаем из системы
            struct passwd* pw = getpwuid(uid);
            if (pw) {
                string username = string(pw->pw_name);
                userCache[uidStr] = username;
                return username;
            }
        } catch (const exception&) {}
        
        userCache[uidStr] = "unknown";
        return "unknown";
    }
};

#endif