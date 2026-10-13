#include "stdafx.h"
#include "MonitorClient.h"
#include <chrono>
#include <exception>
#include <iostream>
#include <windows.h>
#include <winhttp.h>

namespace
{
struct HttpHandle
{
    HINTERNET value = nullptr;

    ~HttpHandle()
    {
        if (value)
        {
            WinHttpCloseHandle(value);
        }
    }
};

bool SendSnapshot(const std::string& message, unsigned short port)
{
    HttpHandle session{WinHttpOpen(L"BaseGames-Monitor/1",
                                   WINHTTP_ACCESS_TYPE_NO_PROXY,
                                   WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS,
                                   0)};
    if (!session.value)
    {
        return false;
    }
    WinHttpSetTimeouts(session.value, 500, 500, 500, 500);
    HttpHandle connection{WinHttpConnect(session.value, L"127.0.0.1", port, 0)};
    if (!connection.value)
    {
        return false;
    }
    HttpHandle request{WinHttpOpenRequest(connection.value,
                                          L"POST",
                                          L"/api/messages",
                                          nullptr,
                                          WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          0)};
    if (!request.value)
    {
        return false;
    }
    // Keep snapshots local even if another program occupies the configured port.
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(
            request.value, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy)))
    {
        return false;
    }
    const wchar_t* headers = L"Content-Type: application/json; charset=utf-8\r\n";
    const DWORD bytes = static_cast<DWORD>(message.size());
    if (!WinHttpSendRequest(request.value,
                            headers,
                            static_cast<DWORD>(-1),
                            const_cast<char*>(message.data()),
                            bytes,
                            bytes,
                            0) ||
        !WinHttpReceiveResponse(request.value, nullptr))
    {
        return false;
    }
    DWORD status = 0, size = sizeof(status);
    return WinHttpQueryHeaders(request.value,
                               WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                               WINHTTP_HEADER_NAME_BY_INDEX,
                               &status,
                               &size,
                               WINHTTP_NO_HEADER_INDEX) &&
           status == 202;
}
}

MonitorClient::~MonitorClient()
{
    Stop();
}

void MonitorClient::Start(const std::string& worldId, unsigned short port)
{
    Stop();
    const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    m_SessionId = std::to_string(stamp) + "-" + std::to_string(GetCurrentProcessId());
    m_Stopped = false;
    try
    {
        m_Worker = std::thread(&MonitorClient::Run, this, port);
    }
    catch (const std::exception& error)
    {
        m_Stopped = true;
        std::cerr << "[Monitor] Worker unavailable: " << error.what() << '\n';
        return;
    }
    std::cout << "[Monitor] world=" << worldId << " session=" << m_SessionId
              << " -> http://127.0.0.1:" << port << "/api/messages\n";
}

void MonitorClient::Stop()
{
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_Stopped = true;
        m_Pending.clear();
    }
    m_Ready.notify_one();
    if (m_Worker.joinable())
    {
        m_Worker.join();
    }
}

void MonitorClient::Publish(std::string snapshot)
{
    if (snapshot.size() > 2 * 1024 * 1024)
    {
        if (!m_Oversized)
        {
            std::cerr << "[Monitor] Snapshot exceeds 2 MiB; publication skipped.\n";
        }
        m_Oversized = true;
        return;
    }
    m_Oversized = false;
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        if (m_Stopped)
        {
            return;
        }
        m_Pending = std::move(snapshot);
    }
    m_Ready.notify_one();
}

bool MonitorClient::Enabled() const
{
    return m_Worker.joinable();
}

const std::string& MonitorClient::SessionId() const
{
    return m_SessionId;
}

void MonitorClient::Run(unsigned short port)
{
    bool connected = false;
    bool firstAttempt = true;
    for (;;)
    {
        std::string message;
        {
            std::unique_lock<std::mutex> lock(m_Mutex);
            m_Ready.wait(lock,
                         [this]()
                         {
                             return m_Stopped || !m_Pending.empty();
                         });
            if (m_Stopped)
            {
                return;
            }
            message.swap(m_Pending);
        }
        const bool success = SendSnapshot(message, port);
        if (firstAttempt || success != connected)
        {
            std::cout
                << (success
                        ? "[Monitor] Collector connected.\n"
                        : "[Monitor] Collector unavailable or message rejected; latest state will retry.\n");
        }
        firstAttempt = false;
        connected = success;
    }
}
