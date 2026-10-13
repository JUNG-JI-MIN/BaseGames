#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

// One bounded latest-snapshot mailbox. The worker never reads World or PerformanceLog.
class MonitorClient
{
public:
    ~MonitorClient();
    void Start(const std::string& worldId, unsigned short port);
    void Stop();
    void Publish(std::string snapshot);
    bool Enabled() const;
    const std::string& SessionId() const;

private:
    void Run(unsigned short port);
    std::string m_SessionId;
    std::string m_Pending;
    std::mutex m_Mutex;
    std::condition_variable m_Ready;
    std::thread m_Worker;
    bool m_Stopped = true;
    bool m_Oversized = false;
};
