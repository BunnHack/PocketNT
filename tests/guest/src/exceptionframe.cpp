#include <windows.h>
#include <cstdio>

static unsigned handled;
static volatile LONG* fault_page;
static LONG CALLBACK handle(EXCEPTION_POINTERS* pointers) {
    const auto* record = pointers->ExceptionRecord;
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters == 2 &&
        record->ExceptionInformation[0] == 0 && record->ExceptionInformation[1] == reinterpret_cast<ULONG_PTR>(fault_page)) {
        DWORD old;
        if (!VirtualProtect(const_cast<LONG*>(fault_page), 4096, PAGE_READWRITE, &old)) return EXCEPTION_CONTINUE_SEARCH;
        ++handled;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (record->ExceptionCode != 0xE1239876 || record->NumberParameters != 2 ||
        record->ExceptionInformation[0] != 0x12345678 || record->ExceptionInformation[1] != 0x87654321)
        return EXCEPTION_CONTINUE_SEARCH;
    ++handled;
    return EXCEPTION_CONTINUE_EXECUTION;
}

int main() {
    const auto handler = AddVectoredExceptionHandler(1, handle);
    if (!handler) return 1;
    const ULONG_PTR arguments[] = {0x12345678, 0x87654321};
    RaiseException(0xE1239876, 0, 2, arguments);
    if (handled != 1) return 1;
    fault_page = static_cast<LONG*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!fault_page) return 1;
    *fault_page = 73;
    DWORD old;
    if (!VirtualProtect(const_cast<LONG*>(fault_page), 4096, PAGE_NOACCESS, &old)) return 1;
    if (*fault_page != 73 || handled != 2) return 1;
    if (!VirtualFree(const_cast<LONG*>(fault_page), 0, MEM_RELEASE) || !RemoveVectoredExceptionHandler(handler)) return 1;
    std::puts("Exception record, parameters and context resume OK");
    return 0;
}
