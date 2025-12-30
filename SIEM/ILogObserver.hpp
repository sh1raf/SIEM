#pragma once
#include <string>

using namespace std;

class ILogObserver
{
public:
    virtual ~ILogObserver() = default;
    virtual void onLogUpdate(const string& source, const string& logLine) = 0;
    virtual void onFileRotated(const string& filePath) = 0;
};