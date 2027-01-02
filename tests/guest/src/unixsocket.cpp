#include <winsock2.h>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

struct LocalAddress {
    ADDRESS_FAMILY family = AF_UNIX;
    char path[108]{};
};

static int fail(const char* operation) {
    std::printf("%s failed: %d\n", operation, WSAGetLastError());
    return 1;
}

int wmain(int argc, wchar_t** argv) {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data)) return 1;
    wchar_t path[MAX_PATH];
    if (argc != 2) {
        if (!GetTempPathW(MAX_PATH, path)) return 1;
        wchar_t name[64];
        std::swprintf(name, 64, L"PocketNT-unix-%lu-\u00e9.sock", GetCurrentProcessId());
        lstrcatW(path, name);
    }
    if (argc == 2) lstrcpyW(path, argv[1]);
    LocalAddress address;
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, address.path, sizeof(address.path), nullptr, nullptr)) return 1;
    SOCKET socket = WSASocketW(AF_UNIX, SOCK_STREAM, 0, nullptr, 0, WSA_FLAG_OVERLAPPED);
    if (socket == INVALID_SOCKET) return fail("AF_UNIX socket");
    if (argc == 2) {
        LocalAddress own;
        const std::string own_path = std::string(address.path) + ".client";
        if (own_path.size() >= sizeof(own.path)) return 1;
        std::memcpy(own.path, own_path.c_str(), own_path.size() + 1);
        if (bind(socket, reinterpret_cast<sockaddr*>(&own), sizeof(own))) return fail("client bind");
        if (connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address))) return fail("connect");
        LocalAddress peer;
        int size = sizeof(peer);
        if (getpeername(socket, reinterpret_cast<sockaddr*>(&peer), &size) || peer.family != AF_UNIX ||
            std::strcmp(peer.path, address.path)) return fail("peer name");
        if (send(socket, "ping", 4, 0) != 4) return fail("send");
        char reply[4];
        if (recv(socket, reply, sizeof(reply), MSG_WAITALL) != 4 || std::memcmp(reply, "pong", 4)) return fail("reply");
        if (shutdown(socket, SD_SEND)) return fail("shutdown");
        closesocket(socket);
        const std::wstring own_file = std::wstring(path) + L".client";
        if (!DeleteFileW(own_file.c_str())) return 1;
        WSACleanup();
        return 0;
    }
    DeleteFileW(path);
    if (bind(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address))) return fail("bind");
    LocalAddress local;
    int size = sizeof(local);
    if (getsockname(socket, reinterpret_cast<sockaddr*>(&local), &size) || local.family != AF_UNIX ||
        std::strcmp(local.path, address.path)) return fail("local name");
    SOCKET duplicate = WSASocketW(AF_UNIX, SOCK_STREAM, 0, nullptr, 0, WSA_FLAG_OVERLAPPED);
    if (duplicate == INVALID_SOCKET) return fail("duplicate socket");
    if (!bind(duplicate, reinterpret_cast<sockaddr*>(&address), sizeof(address)) || WSAGetLastError() != WSAEADDRINUSE)
        return fail("bind collision");
    closesocket(duplicate);
    if (listen(socket, 1)) return fail("listen");
    wchar_t image[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, image, MAX_PATH)) return 1;
    std::wstring command = L"\"" + std::wstring(image) + L"\" \"" + path + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &child)) return 1;
    CloseHandle(child.hThread);
    fd_set ready;
    FD_ZERO(&ready);
    FD_SET(socket, &ready);
    timeval timeout{10, 0};
    if (select(0, &ready, nullptr, nullptr, &timeout) != 1) return fail("accept readiness");
    SOCKET connected = accept(socket, nullptr, nullptr);
    if (connected == INVALID_SOCKET) return fail("accept");
    LocalAddress peer;
    size = sizeof(peer);
    if (getpeername(connected, reinterpret_cast<sockaddr*>(&peer), &size) || peer.family != AF_UNIX ||
        std::string(peer.path) != std::string(address.path) + ".client") return fail("accepted peer name");
    char request[4];
    WSABUF buffer{sizeof(request), request};
    OVERLAPPED operation{};
    operation.hEvent = WSACreateEvent();
    DWORD received = 0, flags = MSG_WAITALL;
    const int result = WSARecv(connected, &buffer, 1, &received, &flags, &operation, nullptr);
    if (result && WSAGetLastError() != WSA_IO_PENDING) return fail("overlapped receive");
    if (WaitForSingleObject(operation.hEvent, 10000) != WAIT_OBJECT_0 ||
        !WSAGetOverlappedResult(connected, &operation, &received, FALSE, &flags) || received != 4 ||
        std::memcmp(request, "ping", 4)) return fail("receive completion");
    WSACloseEvent(operation.hEvent);
    if (!DeleteFileW(path)) return 1;
    SOCKET rebound = WSASocketW(AF_UNIX, SOCK_STREAM, 0, nullptr, 0, WSA_FLAG_OVERLAPPED);
    if (rebound == INVALID_SOCKET || bind(rebound, reinterpret_cast<sockaddr*>(&address), sizeof(address)))
        return fail("unlink and rebind");
    if (send(connected, "pong", 4, 0) != 4 || recv(connected, request, 1, 0) != 0) return fail("response and EOF");
    if (WaitForSingleObject(child.hProcess, 10000) != WAIT_OBJECT_0) return 1;
    DWORD exit;
    if (!GetExitCodeProcess(child.hProcess, &exit) || exit) return 1;
    CloseHandle(child.hProcess);
    closesocket(connected);
    closesocket(socket);
    closesocket(rebound);
    if (!DeleteFileW(path)) return 1;
    WSACleanup();
    std::puts("AF_UNIX pathname, collision, cross-process IO and shutdown OK");
    return 0;
}
