// main.cpp — IGI 2: Covert Strike trainer (retail 1.0, external).
//
// A single standalone Win32 exe: drop it in the game directory, run the
// game, run the trainer.  F2–F6 toggle the cheats (registered as global
// hotkeys, so they work while the game window has focus).  The trainer
// window shows the cheat list, the link status and the notification bar.
//
// The UI is drawn by hand with GDI (no dialogs, no common controls):
// a dark tactical briefing screen — near-black greens, stencil-style
// monospace type, amber accents.  Nothing glossy, nothing glowing.
//
// Build: build.bat (MSVC) or CMakeLists.txt (MinGW).  See README.md.
//
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "trainer.h"

using namespace igi2;

// ---------------------------------------------------------------------------
// Look (dark tactical briefing screen)
// ---------------------------------------------------------------------------
namespace
{
constexpr COLORREF kBg        = RGB(0x0B, 0x0F, 0x0A);  // near-black green
constexpr COLORREF kPanel     = RGB(0x12, 0x1A, 0x10);  // panel green
constexpr COLORREF kPanelLine = RGB(0x2A, 0x3A, 0x22);  // olive rule
constexpr COLORREF kTitle     = RGB(0xE0, 0xA8, 0x3C);  // amber
constexpr COLORREF kText      = RGB(0xC7, 0xD3, 0xB8);  // pale green
constexpr COLORREF kDim       = RGB(0x5C, 0x6B, 0x52);  // dim green
constexpr COLORREF kOn        = RGB(0x8F, 0xD1, 0x4F);  // bright green
constexpr COLORREF kOff       = RGB(0x8A, 0x6A, 0x5A);  // muted (off)
constexpr COLORREF kStandby   = RGB(0xE0, 0xA8, 0x3C);  // amber (armed, no target)
constexpr COLORREF kDanger    = RGB(0xC0, 0x56, 0x3A);  // muted red (deactivated)

constexpr int kClientW = 560;
constexpr int kClientH = 470;
constexpr int kMargin  = 18;

// Notification: how long it flashes, and the blink period.
constexpr DWORD kNotifyMs   = 2500;
constexpr DWORD kBlinkMs    = 180;
constexpr DWORD kFadeMs     = 500;   // last 500 ms fade toward background

Trainer g_trainer;

HFONT g_hFontTitle  = NULL;  // big amber title
HFONT g_hFontHead   = NULL;  // section headers
HFONT g_hFontBody   = NULL;  // cheat rows / status
HFONT g_hFontSmall  = NULL;  // footer / hints

// Notification state (written by the hotkey handler, read by the painter).
char  g_notifyText[128] = "";
DWORD g_notifyStart = 0;
bool  g_notifyOn = true;     // true = activated (amber), false = deactivated (red)
bool  g_notifyActive = false;

HFONT MakeFont(int height, bool bold)
{
    return CreateFontA(height, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                       FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN,
                       "Consolas");
}

COLORREF Blend(COLORREF fg, COLORREF bg, float t)  // t=0 -> fg, t=1 -> bg
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    const int r = static_cast<int>(GetRValue(fg) + (GetRValue(bg) - GetRValue(fg)) * t);
    const int g = static_cast<int>(GetGValue(fg) + (GetGValue(bg) - GetGValue(fg)) * t);
    const int b = static_cast<int>(GetBValue(fg) + (GetBValue(bg) - GetBValue(fg)) * t);
    return RGB(r, g, b);
}

void FillRect(HDC hdc, int x, int y, int w, int h, COLORREF c)
{
    HBRUSH br = CreateSolidBrush(c);
    RECT rc = { x, y, x + w, y + h };
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

void DrawText(HDC hdc, int x, int y, const char* text, COLORREF color,
              HFONT font)
{
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    SelectObject(hdc, font);
    TextOutA(hdc, x, y, text, static_cast<int>(std::strlen(text)));
}

int TextWidth(HDC hdc, const char* text, HFONT font)
{
    SIZE sz = {};
    SelectObject(hdc, font);
    GetTextExtentPoint32A(hdc, text, static_cast<int>(std::strlen(text)), &sz);
    return sz.cx;
}

void DrawRule(HDC hdc, int x, int y, int w)
{
    FillRect(hdc, x, y, w, 1, kPanelLine);
}

// --- the scene -------------------------------------------------------------
void DrawScene(HDC hdc)
{
    FillRect(hdc, 0, 0, kClientW, kClientH, kBg);
    const DWORD now = GetTickCount();

    int y = kMargin;

    // Notification bar (top-left), only while a toggle is fresh.
    if (g_notifyActive)
    {
        const DWORD age = now - g_notifyStart;
        if (age >= kNotifyMs)
        {
            g_notifyActive = false;
        }
        else
        {
            const COLORREF base = g_notifyOn ? kTitle : kDanger;
            bool show = true;
            COLORREF color = base;
            if (age < kNotifyMs - kFadeMs)
            {
                // Blink phase.
                show = ((age / kBlinkMs) % 2) == 0;
            }
            else
            {
                // Fade phase: drift the colour toward the background.
                const float t = static_cast<float>(age - (kNotifyMs - kFadeMs)) /
                                static_cast<float>(kFadeMs);
                color = Blend(base, kBg, t);
            }
            if (show)
            {
                // Accent bar on the left + the message, IGI 2 style
                // (the game flashes its own messages top-left).
                FillRect(hdc, kMargin, y, 4, 26, base);
                FillRect(hdc, kMargin + 4, y, kClientW - 2 * kMargin - 4, 26,
                         kPanel);
                DrawText(hdc, kMargin + 14, y + 6, g_notifyText, color,
                         g_hFontHead);
            }
        }
    }
    y += 26 + 14;

    // Title block.
    DrawText(hdc, kMargin, y, "I.G.I. 2 — COVERT STRIKE", kTitle, g_hFontTitle);
    y += 30;
    DrawText(hdc, kMargin, y, "FIELD TRAINER  //  STANDALONE  //  RETAIL 1.0 EXE",
             kDim, g_hFontSmall);
    y += 20;
    DrawRule(hdc, kMargin, y, kClientW - 2 * kMargin);
    y += 14;

    // Target / link status.
    DrawText(hdc, kMargin, y, "TARGET", kDim, g_hFontHead);
    if (g_trainer.IsGameAttached())
    {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "igi2.exe  —  LINKED   PID %lu   BASE 0x%08X",
                      static_cast<unsigned long>(g_trainer.GamePid()),
                      0x400000u);
        DrawText(hdc, kMargin + 90, y, buf, kOn, g_hFontBody);
    }
    else if (g_trainer.IsAccessDenied())
    {
        DrawText(hdc, kMargin + 90, y,
                 "igi2.exe found — ACCESS DENIED: run trainer as Administrator",
                 kDanger, g_hFontBody);
    }
    else
    {
        DrawText(hdc, kMargin + 90, y, "WAITING FOR igi2.exe ...",
                 kStandby, g_hFontBody);
    }
    y += 26;
    DrawRule(hdc, kMargin, y, kClientW - 2 * kMargin);
    y += 16;

    // Cheat list header.
    DrawText(hdc, kMargin, y, "CHEATS", kDim, g_hFontHead);
    DrawText(hdc, kClientW - kMargin - TextWidth(hdc, "STATE", g_hFontHead),
             y, "STATE", kDim, g_hFontHead);
    y += 22;

    // Cheat rows.
    for (int i = 0; i < Trainer::kCheatCount; ++i)
    {
        const CheatDef& c = Trainer::kCheats[i];
        const bool on = g_trainer.IsCheatOn(i);
        const bool avail = g_trainer.IsCheatAvailable(i);

        const int rowY = y;
        const int rowH = 34;
        // Row panel (alternating shade so the list reads as a table).
        if (i % 2 == 0)
            FillRect(hdc, kMargin, rowY, kClientW - 2 * kMargin, rowH, kPanel);
        FillRect(hdc, kMargin, rowY + rowH - 1, kClientW - 2 * kMargin, 1,
                 kPanelLine);

        // Key box: [F2]
        char keyBuf[16];
        std::snprintf(keyBuf, sizeof(keyBuf), "[%s]", c.keyLabel);
        const int keyX = kMargin + 10;
        const int keyW = TextWidth(hdc, keyBuf, g_hFontHead) + 12;
        // Key box outline.
        {
            HPEN pen = CreatePen(PS_SOLID, 1, on ? kOn : kPanelLine);
            HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(NULL_BRUSH)));
            HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
            Rectangle(hdc, keyX, rowY + 7, keyX + keyW, rowY + 27);
            SelectObject(hdc, oldPen);
            SelectObject(hdc, oldBr);
            DeleteObject(pen);
        }
        DrawText(hdc, keyX + 6, rowY + 10, keyBuf, on ? kOn : kText,
                 g_hFontHead);

        // Cheat name.
        const int nameX = keyX + keyW + 14;
        DrawText(hdc, nameX, rowY + 10, c.name, on ? kText : kDim,
                 g_hFontBody);

        // State (right aligned).
        const char* state = "OFF";
        COLORREF stateColor = kOff;
        if (!c.verified)
        {
            state = "UNVERIFIED";
            stateColor = kStandby;
        }
        else if (on && avail)
        {
            state = "ON";
            stateColor = kOn;
        }
        else if (on && !avail)
        {
            state = "STANDBY";
            stateColor = kStandby;
        }
        const int stateW = TextWidth(hdc, state, g_hFontHead);
        const int stateX = kClientW - kMargin - 10 - stateW;

        // Dotted leader between the name and the state.
        const int nameEnd = nameX + TextWidth(hdc, c.name, g_hFontBody);
        const int dotsStart = nameEnd + 10;
        const int dotsEnd = stateX - 10;
        if (dotsEnd > dotsStart)
        {
            SetTextColor(hdc, kDim);
            SelectObject(hdc, g_hFontBody);
            int x = dotsStart;
            while (x < dotsEnd)
            {
                TextOutA(hdc, x, rowY + 10, ".", 1);
                x += 7;
            }
        }
        DrawText(hdc, stateX, rowY + 10, state, stateColor, g_hFontHead);
        y += rowH + 4;
    }

    y += 8;
    DrawRule(hdc, kMargin, y, kClientW - 2 * kMargin);
    y += 12;

    // Footer.
    DrawText(hdc, kMargin, y,
             "F2-F6 toggle while the game is focused (global hotkeys).",
             kDim, g_hFontSmall);
    y += 18;
    DrawText(hdc, kMargin, y,
             "Addresses verified against the 1.0 decomp — see README.md.",
             kDim, g_hFontSmall);
    y += 18;
    DrawText(hdc, kMargin, y,
             "STANDBY = cheat on, but no target yet (menu / no weapon).",
             kDim, g_hFontSmall);
}

}  // namespace

// --- window ----------------------------------------------------------------
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
    {
        g_hFontTitle = MakeFont(24, true);
        g_hFontHead  = MakeFont(15, true);
        g_hFontBody  = MakeFont(15, false);
        g_hFontSmall = MakeFont(13, false);
        // Global hotkeys F2..F6 (no modifiers) — they fire even while
        // the game window has focus.
        for (int i = 0; i < Trainer::kCheatCount; ++i)
            RegisterHotKey(hwnd, 100 + i, 0, Trainer::kCheats[i].vk);
        g_trainer.Start();
        // 100 ms repaint: keeps the status line and the notification
        // animation live without the user having to touch the window.
        SetTimer(hwnd, 1, 100, NULL);
        return 0;
    }
    case WM_HOTKEY:
    {
        const int index = static_cast<int>(wParam) - 100;
        if (index >= 0 && index < Trainer::kCheatCount)
        {
            const bool wasOn = g_trainer.IsCheatOn(index);
            g_trainer.ToggleCheat(index);
            const bool isOn = g_trainer.IsCheatOn(index);
            if (isOn != wasOn)
            {
                std::snprintf(g_notifyText, sizeof(g_notifyText),
                              "CHEAT %s %s!", Trainer::kCheats[index].name,
                              isOn ? "ACTIVATED" : "DEACTIVATED");
                // Upper-case the name part for the stencil look.
                for (char* p = g_notifyText; *p; ++p)
                    *p = static_cast<char>(toupper(static_cast<unsigned char>(*p)));
                g_notifyOn = isOn;
                g_notifyStart = GetTickCount();
                g_notifyActive = true;
            }
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_TIMER:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;  // we paint everything ourselves (double buffered)
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        // Double buffer: draw to a memory DC, then blit once.
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, kClientW, kClientH);
        HBITMAP oldBmp = static_cast<HBITMAP>(SelectObject(mem, bmp));
        DrawScene(mem);
        BitBlt(hdc, 0, 0, kClientW, kClientH, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        for (int i = 0; i < Trainer::kCheatCount; ++i)
            UnregisterHotKey(hwnd, 100 + i);
        g_trainer.Stop();
        if (g_hFontTitle) DeleteObject(g_hFontTitle);
        if (g_hFontHead)  DeleteObject(g_hFontHead);
        if (g_hFontBody)  DeleteObject(g_hFontBody);
        if (g_hFontSmall) DeleteObject(g_hFontSmall);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow)
{
    const char* kClass = "IGI2TrainerWindow";
    WNDCLASSA wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(kBg);
    wc.lpszClassName = kClass;
    if (!RegisterClassA(&wc))
        return 1;

    RECT rc = { 0, 0, kClientW, kClientH };
    AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                         WS_MINIMIZEBOX, FALSE);
    HWND hwnd = CreateWindowExA(
        WS_EX_TOPMOST, kClass, "I.G.I. 2 — Covert Strike Trainer",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hInst, NULL);
    if (!hwnd)
        return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return static_cast<int>(msg.wParam);
}
