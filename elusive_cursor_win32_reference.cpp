/*
 * Optional Win32 reference only.
 * This file is NOT compiled by the Linux Makefile.
 *
 * It is included because the assignment text mentions Win32 APIs:
 * GetCursorPos, SetCursorPos, GetSystemMetrics, SetTimer, RegisterHotKey.
 *
 * Build on Windows with Code::Blocks/MinGW or Visual Studio Developer Prompt:
 *   g++ elusive_cursor_win32_reference.cpp -o elusive_cursor.exe -mwindows
 *
 * Safety:
 *   Press Ctrl + Alt + Q to exit.
 */

#ifdef _WIN32
#include <windows.h>
#include <cstdlib>
#include <ctime>

#define HOTKEY_ID 1
#define TIMER_ID  2

void jitter_cursor() {
    POINT p;
    if (!GetCursorPos(&p)) return;

    int screen_w = GetSystemMetrics(SM_CXSCREEN);
    int screen_h = GetSystemMetrics(SM_CYSCREEN);

    int new_x = p.x;
    int new_y = p.y;

    /* Example protected area: bottom-left corner, similar to Start button area. */
    if (p.x < 160 && p.y > screen_h - 160) {
        new_x = p.x + 60;
        new_y = p.y - 60;
    } else {
        new_x = p.x + (std::rand() % 21 - 10);
        new_y = p.y + (std::rand() % 21 - 10);
    }

    if (new_x < 0) new_x = 0;
    if (new_y < 0) new_y = 0;
    if (new_x >= screen_w) new_x = screen_w - 1;
    if (new_y >= screen_h) new_y = screen_h - 1;

    SetCursorPos(new_x, new_y);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
    std::srand((unsigned)std::time(nullptr));

    /* Ctrl + Alt + Q closes the program. */
    RegisterHotKey(NULL, HOTKEY_ID, MOD_CONTROL | MOD_ALT, 'Q');

    /* Trigger every 2 seconds. */
    SetTimer(NULL, TIMER_ID, 2000, NULL);

    MessageBox(NULL,
               "Elusive Cursor demo running. Press Ctrl+Alt+Q to stop.",
               "OS Project Demo",
               MB_OK | MB_ICONINFORMATION);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WM_HOTKEY && msg.wParam == HOTKEY_ID) {
            break;
        }
        if (msg.message == WM_TIMER && msg.wParam == TIMER_ID) {
            jitter_cursor();
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    KillTimer(NULL, TIMER_ID);
    UnregisterHotKey(NULL, HOTKEY_ID);
    return 0;
}
#endif
