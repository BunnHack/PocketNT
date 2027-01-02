#include <windows.h>
#include <cstdio>

struct QueueOptions { DWORD size; DWORD thread; DWORD apartment; };
int main() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) return 1;
    HMODULE module = LoadLibraryW(L"CoreMessaging.dll");
    if (!module) return 1;
    using CreateQueue = HRESULT (WINAPI*)(QueueOptions, IUnknown**);
    auto create = reinterpret_cast<CreateQueue>(GetProcAddress(module, "CreateDispatcherQueueController"));
    if (!create) return 1;
    IUnknown* controller = nullptr;
    hr = create({sizeof(QueueOptions), 2, 0}, &controller);  // current thread, existing apartment
    if (FAILED(hr) || !controller) { std::printf("DispatcherQueue failed: %08lx\n", hr); return 1; }
    controller->Release();
    // CoreMessaging owns the thread's queue until thread exit; keep its module loaded.
    CoUninitialize();
    std::puts("CoreMessaging current-thread DispatcherQueue OK");
    return 0;
}
