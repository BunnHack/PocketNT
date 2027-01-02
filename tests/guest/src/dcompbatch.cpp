#include <windows.h>
#include <dcomp.h>
#include <cstdio>

#define CHECK(call) do { const HRESULT result = (call); if (FAILED(result)) { std::printf("DirectComposition line %d: %08lx\n", __LINE__, result); return 1; } } while (0)

int main() {
    IDCompositionDevice* device = nullptr;
    CHECK(DCompositionCreateDevice(nullptr, __uuidof(IDCompositionDevice), reinterpret_cast<void**>(&device)));
    IDCompositionVisual* root = nullptr;
    IDCompositionVisual* child = nullptr;
    CHECK(device->CreateVisual(&root));
    CHECK(device->CreateVisual(&child));
    CHECK(child->SetOffsetX(12.0f));
    CHECK(child->SetOffsetY(18.0f));
    CHECK(root->AddVisual(child, TRUE, nullptr));
    CHECK(device->Commit());
    CHECK(device->WaitForCommitCompletion());
    CHECK(root->RemoveVisual(child));
    CHECK(device->Commit());
    CHECK(device->WaitForCommitCompletion());
    child->Release();
    root->Release();
    device->Release();
    std::puts("DirectComposition create, properties and commit OK");
    return 0;
}
