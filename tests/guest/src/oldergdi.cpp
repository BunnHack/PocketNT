// Also run with a build 22621 root: gdi32 uses NtGdiInit, not NtGdiInit2.
#include <windows.h>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::printf("GDI failed at line %d, error %lu\n", __LINE__, GetLastError()); return 1; } } while (0)

int main() {
    HDC dc = CreateCompatibleDC(nullptr);
    CHECK(dc);
    HPEN pen = CreatePen(PS_SOLID, 3, RGB(12, 34, 56));
    CHECK(pen);
    LOGPEN lp{};
    CHECK(GetObjectW(pen, sizeof(lp), &lp) == sizeof(lp));
    CHECK(lp.lopnStyle == PS_SOLID && lp.lopnWidth.x == 3 && lp.lopnColor == RGB(12, 34, 56));
    HGDIOBJ old = SelectObject(dc, pen);
    CHECK(old && old != HGDI_ERROR);
    CHECK(GetCurrentObject(dc, OBJ_PEN) == pen);
    HBRUSH brush = CreateSolidBrush(RGB(65, 43, 21));
    CHECK(brush);
    LOGBRUSH lb{};
    CHECK(GetObjectW(brush, sizeof(lb), &lb) == sizeof(lb));
    CHECK(lb.lbStyle == BS_SOLID && lb.lbColor == RGB(65, 43, 21));
    CHECK(GetStockObject(DEFAULT_GUI_FONT));
    CHECK(SelectObject(dc, old) == pen);
    CHECK(DeleteObject(pen));
    CHECK(DeleteObject(brush));
    CHECK(DeleteDC(dc));
    std::puts("GDI initialization and handle attributes OK");
    return 0;
}
