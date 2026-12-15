#include "IPC.h"
#include "Util.h"
#include <vector>

namespace ipc {

DWORD WINAPI IpcServer::ThreadProc(LPVOID lpParam) {
    auto* self = static_cast<IpcServer*>(lpParam);
    while (self->m_running) {
        self->m_pipe = CreateNamedPipeW(
            PIPE_NAME,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            4096, 4096, 0, nullptr);
        if (self->m_pipe == INVALID_HANDLE_VALUE) { Sleep(100); continue; }

        BOOL connected = ConnectNamedPipe(self->m_pipe, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
        if (!connected) { CloseHandle(self->m_pipe); continue; }

        Packet pkt;
        DWORD read = 0;
        if (!ReadFile(self->m_pipe, &pkt, sizeof(pkt), &read, nullptr) || read != sizeof(pkt)) {
            CloseHandle(self->m_pipe); continue;
        }
        std::vector<uint8_t> payload(pkt.payloadSize);
        if (pkt.payloadSize && !ReadFile(self->m_pipe, payload.data(), pkt.payloadSize, &read, nullptr)) {
            CloseHandle(self->m_pipe); continue;
        }
        if (self->m_handler) self->m_handler(pkt.cmd, payload.data(), pkt.payloadSize, self->m_pipe);

        FlushFileBuffers(self->m_pipe);
        DisconnectNamedPipe(self->m_pipe);
        CloseHandle(self->m_pipe);
        self->m_pipe = INVALID_HANDLE_VALUE;
    }
    return 0;
}

bool IpcServer::Start(HandlerFunc handler) {
    if (m_running) return false;
    m_handler = handler;
    m_running = true;
    m_thread = CreateThread(nullptr, 0, ThreadProc, this, 0, nullptr);
    return m_thread != nullptr;
}

void IpcServer::Stop() {
    m_running = false;
    if (m_pipe != INVALID_HANDLE_VALUE) { CloseHandle(m_pipe); m_pipe = INVALID_HANDLE_VALUE; }
    if (m_thread) { WaitForSingleObject(m_thread, 1000); CloseHandle(m_thread); m_thread = nullptr; }
}

bool IpcServer::SendResponse(HANDLE hClient, Cmd cmd, const void* data, uint32_t size) {
    Packet pkt{ cmd, size };
    DWORD written;
    return WriteFile(hClient, &pkt, sizeof(pkt), &written, nullptr) &&
           (size == 0 || WriteFile(hClient, data, size, &written, nullptr));
}

bool IpcClient::Send(Cmd cmd, const void* data, uint32_t size,
                     void* outBuf, uint32_t outSize, uint32_t* outRead) {
    HANDLE h = CreateFileW(PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    Packet pkt{ cmd, size };
    DWORD written;
    bool ok = WriteFile(h, &pkt, sizeof(pkt), &written, nullptr) &&
              (size == 0 || WriteFile(h, data, size, &written, nullptr));

    if (ok && outBuf && outSize) {
        DWORD read = 0;
        ok = ReadFile(h, outBuf, outSize, &read, nullptr);
        if (outRead) *outRead = read;
    }
    CloseHandle(h);
    return ok;
}

} // namespace ipc