// Run on 22621 as well: the flip token's RemainingTokens field changes the later offsets.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <cstdio>
#include <initializer_list>

#define CHECK(x) do { const HRESULT result = (x); if (FAILED(result)) { std::printf("Flip frames line %d: %08lx\n", __LINE__, result); return 1; } } while (0)

static void pump(DWORD delay) {
    const ULONGLONG until = GetTickCount64() + delay;
    do {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        Sleep(2);
    } while (GetTickCount64() < until);
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetProcessDPIAware();
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.lpszClassName = L"PocketNT-flipframes";
    if (!RegisterClassW(&wc)) return 1;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    CHECK(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                           nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context));
    IDXGIDevice* dxgi;
    IDXGIAdapter* adapter;
    IDXGIFactory2* factory;
    CHECK(device->QueryInterface(IID_PPV_ARGS(&dxgi)));
    CHECK(dxgi->GetAdapter(&adapter));
    CHECK(adapter->GetParent(IID_PPV_ARGS(&factory)));
    for (bool composed : {false, true}) {
        HWND window = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"Flip frames", WS_POPUP | WS_VISIBLE,
                                      80, 80, 160, 120, nullptr, nullptr, nullptr, nullptr);
        if (!window) return 1;
        pump(100);
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = 160;
        desc.Height = 120;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = composed ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;
        IDXGISwapChain1* chain;
        IDCompositionDevice* composition = nullptr;
        IDCompositionTarget* target = nullptr;
        IDCompositionVisual* visual = nullptr;
        if (!composed) CHECK(factory->CreateSwapChainForHwnd(device, window, &desc, nullptr, nullptr, &chain));
        if (composed) {
            CHECK(factory->CreateSwapChainForComposition(device, &desc, nullptr, &chain));
            CHECK(DCompositionCreateDevice(dxgi, IID_PPV_ARGS(&composition)));
            CHECK(composition->CreateTargetForHwnd(window, TRUE, &target));
            CHECK(composition->CreateVisual(&visual));
            CHECK(visual->SetContent(chain));
            CHECK(target->SetRoot(visual));
            CHECK(composition->Commit());
        }
        for (int frame = 0; frame < 8; ++frame) {
            ID3D11Texture2D* texture;
            ID3D11RenderTargetView* view;
            CHECK(chain->GetBuffer(0, IID_PPV_ARGS(&texture)));
            CHECK(device->CreateRenderTargetView(texture, nullptr, &view));
            const BYTE red = 40 + frame * 20, green = 180 - frame * 10, blue = 25 + frame * 5;
            const float color[] = {red / 255.f, green / 255.f, blue / 255.f, 1};
            context->ClearRenderTargetView(view, color);
            view->Release();
            texture->Release();
            CHECK(chain->Present(0, 0));
            COLORREF pixel = CLR_INVALID;
            for (int attempt = 0; attempt < 100; ++attempt) {
                pump(10);
                HDC screen = GetDC(nullptr);
                pixel = GetPixel(screen, 160, 140);
                ReleaseDC(nullptr, screen);
                if (pixel == RGB(red, green, blue)) break;
            }
            if (pixel != RGB(red, green, blue)) {
                std::printf("Flip frames %s frame %d: pixel %06lx expected %06lx\n", composed ? "composition" : "window", frame,
                            pixel, RGB(red, green, blue));
                return 1;
            }
        }
        if (visual) visual->Release();
        if (target) target->Release();
        if (composition) composition->Release();
        chain->Release();
        context->ClearState();
        context->Flush();
        DestroyWindow(window);
        pump(50);
    }
    factory->Release();
    adapter->Release();
    dxgi->Release();
    context->Release();
    device->Release();
    UnregisterClassW(wc.lpszClassName, nullptr);
    std::puts("Flip frames: window and composition pixels, eight frames each OK");
    return 0;
}
