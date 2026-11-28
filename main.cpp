// main.cpp — IGI 2: Covert Strike trainer (external).
//
// A single standalone Win32 exe: drop it in the game directory, run the
// game, run the trainer.  F2–F6 toggle the cheats (registered as global
// hotkeys, so they work while the game window has focus).  The trainer
// window shows only what it has to: the title, the link status, the
// cheat list, and the detected exe version.  Nothing else.
//
// The UI is drawn by hand with GDI (no dialogs, no common controls):
// a dark tactical briefing screen — near-black greens, amber title,
// pale green text.  Nothing glossy, nothing glowing, no explanatory
// text in the window at all — the README carries the details.
//
// Build: build.bat (MSVC) or CMakeLists.txt (MinGW).  See README.md.
//
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "trainer.h"

using namespace igi2;

// ---------------------------------------------------------------------------
// Look (dark tactical briefing screen, used sparingly)
// ---------------------------------------------------------------------------
namespace
{
constexpr COLORREF kBg       = RGB(0x0B, 0x0F, 0x0A);  // near-black green
constexpr COLORREF kTitle    = RGB(0xE0, 0xA8, 0x3C);  // amber
constexpr COLORREF kText     = RGB(0xC7, 0xD3, 0xB8);  // pale green
constexpr COLORREF kDim      = RGB(0x5C, 0x6B, 0x52);  // dim green
constexpr COLORREF kOn       = RGB(0x8F, 0xD1, 0x4F);  // bright green
constexpr COLORREF kOff      = RGB(0x6E, 0x6E, 0x6E);  // dim grey
constexpr COLORREF kDanger   = RGB(0xC0, 0x56, 0x3A);  // muted red
constexpr COLORREF kHairline = RGB(0x2A, 0x3A, 0x22);  // olive rule

constexpr int kClientW = 480;
constexpr int kClientH = 360;
constexpr int kMargin  = 20;

// Notification: how long it flashes, and the blink period.
constexpr DWORD kNotifyMs = 2500;
constexpr DWORD kBlinkMs  = 180;
constexpr DWORD kFadeMs   = 500;   // last 500 ms fade toward background

Trainer g_trainer;

HFONT g_hFontTitle = NULL;  // title
HFONT g_hFontHead  = NULL;  // notification / state
HFONT g_hFontBody  = NULL;  // cheat rows / status
HFONT g_hFontSmall = NULL;  // footer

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

// --- the scene -------------------------------------------------------------
void DrawScene(HDC hdc)
{
    FillRect(hdc, 0, 0, kClientW, kClientH, kBg);
    const DWORD now = GetTickCount();

    int y = kMargin;

    // Notification band (fixed height, so the layout never shifts).
    // One clean line of text only — no bar, no panel behind it.
    const int kNotifyH = 20;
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
                DrawText(hdc, kMargin, y, g_notifyText, color, g_hFontHead);
        }
    }
    y += kNotifyH + 10;

    // Title.
    DrawText(hdc, kMargin, y, "I.G.I. 2 — TRAINER", kTitle, g_hFontTitle);
    y += 32;

    // Status: one line — a small coloured dot + short text.
    COLORREF dotColor = kTitle;
    const char* statusText = "Waiting for igi2.exe…";
    if (g_trainer.IsGameAttached())
    {
        dotColor = kOn;
        statusText = "Connected";
    }
    else if (g_trainer.IsAccessDenied())
    {
        dotColor = kDanger;
        statusText = "Access denied — run as administrator";
    }
    {
        HBRUSH br = CreateSolidBrush(dotColor);
        HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, br));
        HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(NULL_PEN)));
        Ellipse(hdc, kMargin, y + 3, kMargin + 10, y + 13);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBr);
        DeleteObject(br);
    }
    DrawText(hdc, kMargin + 16, y, statusText, kText, g_hFontBody);
    y += 32;

    // Cheat rows: key + name on the left, state on the right.
    for (int i = 0; i < Trainer::kCheatCount; ++i)
    {
        const CheatDef& c = Trainer::kCheats[i];
        const bool on = g_trainer.IsCheatOn(i);
        const bool avail = g_trainer.IsCheatAvailable(i);

        const char* state = "OFF";
        COLORREF stateColor = kOff;
        if (!c.verified)
        {
            state = "UNVERIFIED";
            stateColor = kTitle;
        }
        else if (on && avail)
        {
            state = "ON";
            stateColor = kOn;
        }
        else if (on && !avail)
        {
            state = "ARMED";
            stateColor = kTitle;
        }

        DrawText(hdc, kMargin, y, c.keyLabel, kDim, g_hFontBody);
        DrawText(hdc, kMargin + 34, y, c.name, on ? kText : kDim,
                 g_hFontBody);
        const int stateW = TextWidth(hdc, state, g_hFontHead);
        DrawText(hdc, kClientW - kMargin - stateW, y, state, stateColor,
                 g_hFontHead);
        y += 40;
    }

    // One hairline under the list, then the footer.
    FillRect(hdc, kMargin, y, kClientW - 2 * kMargin, 1, kHairline);
    y += 14;

    // Footer: the detected exe version, nothing else.
    char ver[64];
    const char* v = g_trainer.GameVersion();
    if (v && *v)
        std::snprintf(ver, sizeof(ver), "igi2.exe %s", v);
    else
        std::snprintf(ver, sizeof(ver), "igi2.exe — version unknown");
    DrawText(hdc, kMargin, y, ver, kDim, g_hFontSmall);
}

}  // namespace

// --- window ----------------------------------------------------------------
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
    {
        g_hFontTitle = MakeFont(20, true);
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
        WS_EX_TOPMOST, kClass, "I.G.I. 2 — Trainer",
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
