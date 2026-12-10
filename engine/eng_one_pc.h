/*
 * eng_one_pc.h -- COPIES STARTED TOGETHER ON ONE PC close together. Header only: every host includes it and calls
 * eng_one_pc_start() once its window is open.
 *
 * The launcher's Test and Party ways and Driver's Eyes' three screens set N22_ONE_PC for their copies. The player closing one closes
 * them all: each other running copy of this same program is asked to close (its settings saved as on any quit), and ended after 3 s
 * if it has not. Only the FIRST copy to quit does this. The ones it closes must not turn round and close it: both would wait out the
 * 3 s and end each other. A restart is not a quit: whoever starts the program again calls eng_one_pc_restarting() first.
 */
#ifndef ENG_ONE_PC_H
#define ENG_ONE_PC_H
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static DWORD eng_one_pc_pid[16]; static int eng_one_pc_n;
static BOOL CALLBACK eng_one_pc_close(HWND h, LPARAM lp)
{
    (void)lp; DWORD pid; GetWindowThreadProcessId(h, &pid);
    for (int i = 0; i < eng_one_pc_n; i++) if (eng_one_pc_pid[i] == pid && IsWindowVisible(h)) PostMessageA(h, WM_CLOSE, 0, 0);
    return TRUE;
}
static void eng_one_pc_quit(void)                        /* atexit */
{
    const char *e = getenv("N22_ONE_PC"); if (!e || !*e) return;
    char me[MAX_PATH], name[MAX_PATH + 32]; if (!GetModuleFileNameA(NULL, me, MAX_PATH)) return;
    snprintf(name, sizeof name, "Local\\polygonizer-closing-%s", me);
    for (char *c = name + 6; *c; c++) if (*c == '\\') *c = '/';
    HANDLE first = CreateMutexA(NULL, FALSE, name);      /* (held until this process ends, which is after the others have) */
    if (first && GetLastError() == ERROR_ALREADY_EXISTS) return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32 pe = { .dwSize = sizeof pe }; HANDLE hs[16];
    for (BOOL ok = Process32First(snap, &pe); ok && eng_one_pc_n < 16; ok = Process32Next(snap, &pe)) {
        if (pe.th32ProcessID == GetCurrentProcessId()) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
        if (!h) continue;
        char path[MAX_PATH]; DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameA(h, 0, path, &n) && !_stricmp(path, me)) { hs[eng_one_pc_n] = h; eng_one_pc_pid[eng_one_pc_n++] = pe.th32ProcessID; }
        else CloseHandle(h);
    }
    CloseHandle(snap);
    if (!eng_one_pc_n) return;
    fprintf(stderr, "[HOST] closing the %d other cop%s of the game\n", eng_one_pc_n, eng_one_pc_n == 1 ? "y" : "ies");
    EnumWindows(eng_one_pc_close, 0);
    for (int i = 0; i < eng_one_pc_n; i++) {
        if (WaitForSingleObject(hs[i], 3000) == WAIT_TIMEOUT) { fprintf(stderr, "[HOST] a copy did not close: ended\n"); TerminateProcess(hs[i], 0); }
        CloseHandle(hs[i]);
    }
}
static inline void eng_one_pc_start(void)      { static int reg; if (!reg) { reg = 1; atexit(eng_one_pc_quit); } }
static inline void eng_one_pc_restarting(void) { _putenv("N22_ONE_PC="); }   /* after the new copy has been started: it needs the setting */
#else
static inline void eng_one_pc_start(void) {}
static inline void eng_one_pc_restarting(void) {}
#endif
#endif
