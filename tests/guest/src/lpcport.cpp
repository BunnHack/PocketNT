// Legacy LPC connection-port lifetime. The reserved LSASS monitor handshake is
// covered separately by starting an unmodified build 22621 lsass in the fixture.
#include <windows.h>
#include <winternl.h>
#include <cstdio>
#include <cwchar>

int main() {
    using CreatePort = NTSTATUS (NTAPI*)(PHANDLE, POBJECT_ATTRIBUTES, ULONG, ULONG, ULONG);
    auto create = reinterpret_cast<CreatePort>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtCreatePort"));
    if (!create) return 1;
    wchar_t name[100];
    swprintf(name, 100, L"\\BaseNamedObjects\\PocketNT-Lpc-%lu", GetCurrentProcessId());
    UNICODE_STRING text{};
    text.Buffer = name;
    text.Length = static_cast<USHORT>(wcslen(name) * sizeof(wchar_t));
    text.MaximumLength = text.Length + sizeof(wchar_t);
    OBJECT_ATTRIBUTES attrs{};
    attrs.Length = sizeof(attrs);
    attrs.ObjectName = &text;
    attrs.Attributes = 0x40;  // OBJ_CASE_INSENSITIVE
    HANDLE port = nullptr;
    NTSTATUS status = create(&port, &attrs, 0x30, 0x100, 0);
    if (status != 0 || !port) { std::printf("LPC create failed: %08lx\n", status); return 1; }
    HANDLE other = nullptr;
    status = create(&other, &attrs, 0x30, 0x100, 0);
    if (status != static_cast<NTSTATUS>(0xc0000035)) { std::printf("LPC collision failed: %08lx\n", status); return 1; }
    if (!CloseHandle(port)) return 1;
    status = create(&port, &attrs, 0x30, 0x100, 0);
    if (status != 0 || !CloseHandle(port)) { std::printf("LPC reopen failed: %08lx\n", status); return 1; }
    std::puts("LPC create, collision and last-handle cleanup OK");
    return 0;
}
