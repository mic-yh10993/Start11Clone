#pragma once
#include <windows.h>
#include <cstdint>
#include <functional>
#include <vector>

namespace ipc {

constexpr wchar_t PIPE_NAME[] = L"\\\\.\\pipe\\Start11Clone_IPC";

enum Cmd : uint32_t {
    GetSettings = 0,
    SetSettings = 1,
    ToggleStartMenu = 2,
    ReloadConfig = 3,
    Exit = 4
};

struct Packet {
    Cmd cmd;
    uint32_t payloadSize;
};

using HandlerFunc = void(*)(Cmd, const void*, uint32_t, HANDLE);

class IpcServer {
    HANDLE m_pipe = INVALID_HANDLE_VALUE;
    HANDLE m_thread = nullptr;
    bool m_running = false;
    HandlerFunc m_handler = nullptr;

    static DWORD WINAPI ThreadProc(LPVOID lpParam);

public:
    IpcServer() = default;
    ~IpcServer() { Stop(); }

    bool Start(HandlerFunc handler);
    void Stop();
    bool SendResponse(HANDLE hClient, Cmd cmd, const void* data, uint32_t size);
};

class IpcClient {
public:
    static bool Send(Cmd cmd, const void* data = nullptr, uint32_t size = 0,
                     void* outBuf = nullptr, uint32_t outSize = 0, uint32_t* outRead = nullptr);
};

} // namespace ipc