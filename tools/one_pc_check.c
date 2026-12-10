/* CHECK of engine/eng_one_pc.h (copies started together on one PC close together). No game and no network.
 *   gcc -I engine -o one_pc_check.exe tools/one_pc_check.c -lgdi32 && ./one_pc_check.exe
 * It copies itself to one_pc_copy.exe and runs sets of three of that, each a small window; exit code 0 = every case passed. */
#include "eng_one_pc.h"

static int stuck, restart;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_CLOSE) { if (!stuck) PostQuitMessage(0); return 0; }   /* "stuck": a copy that will not close */
    return DefWindowProcA(h, m, w, l);
}
static int copy_main(int leader, int n)
{
    WNDCLASSA c = { .lpfnWndProc = proc, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "one_pc_check" };
    RegisterClassA(&c);
    CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, "one_pc_check", "check", WS_POPUP | WS_VISIBLE, 10 + 60 * n, 10, 50, 50, NULL, NULL, c.hInstance, NULL);
    eng_one_pc_start();
    const DWORD t0 = GetTickCount();
    for (MSG m;;) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) exit(0); DispatchMessageA(&m); }
        if (leader && GetTickCount() - t0 > 1000) { if (restart) eng_one_pc_restarting(); exit(0); }   /* the player closes this one */
        if (GetTickCount() - t0 > 12000) _exit(9);                                                     /* (never left behind) */
        Sleep(10);
    }
}
static int run(const char *name, const char *how, DWORD want_ms_lo, DWORD want_ms_hi, int others_close)
{
    HANDLE p[3]; const DWORD t0 = GetTickCount();
    SetEnvironmentVariableA("N22_ONE_PC", "1");
    for (int i = 0; i < 3; i++) {
        char cmd[128]; snprintf(cmd, sizeof cmd, "one_pc_copy.exe %s %d", i == 1 ? how : !strcmp(how, "stuck") && i == 2 ? "hang" : "stay", i);
        STARTUPINFOA si = { .cb = sizeof si }; PROCESS_INFORMATION pi;
        if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("cannot start a copy\n"); exit(2); }
        CloseHandle(pi.hThread); p[i] = pi.hProcess;
    }
    WaitForSingleObject(p[1], 11000);
    const DWORD t = GetTickCount() - t0;
    const int gone = (WaitForSingleObject(p[0], 200) == WAIT_OBJECT_0) + (WaitForSingleObject(p[2], 200) == WAIT_OBJECT_0);
    const int ok = gone == (others_close ? 2 : 0) && t >= want_ms_lo && t <= want_ms_hi;
    printf("%s: the first to quit was gone after %lu ms, %d of the 2 others closed: %s\n", name, (unsigned long)t, gone, ok ? "ok" : "FAILED");
    for (int i = 0; i < 3; i++) { TerminateProcess(p[i], 0); WaitForSingleObject(p[i], 1000); CloseHandle(p[i]); }
    return ok;
}
int main(int argc, char **argv)
{
    if (argc > 2) {
        stuck = !strcmp(argv[1], "hang"); restart = !strcmp(argv[1], "restart");
        return copy_main(!stuck && strcmp(argv[1], "stay") != 0, atoi(argv[2]));
    }
    char me[MAX_PATH]; GetModuleFileNameA(NULL, me, MAX_PATH);
    if (!CopyFileA(me, "one_pc_copy.exe", FALSE)) { printf("cannot copy the program\n"); return 2; }
    int ok = run("quit", "quit", 900, 2500, 1);          /* all gone well inside the 3 s: the closed ones do not close the first */
    ok &= run("a copy that will not close", "stuck", 3800, 6000, 1);
    ok &= run("restart", "restart", 900, 2500, 0);
    Sleep(200); DeleteFileA("one_pc_copy.exe");
    printf(ok ? "all passed\n" : "FAILED\n");
    return !ok;
}
