/* platform.h -- what the launcher needs from Windows / Linux (header only, included once by launcher.c): files by UTF-8 path, a
 * folder chooser, starting a game and seeing it end, a web page opened, one HTTPS GET (the update check). */
#ifndef LAUNCHER_PLATFORM_H
#define LAUNCHER_PLATFORM_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <commdlg.h>
#include <tlhelp32.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <dirent.h>
#endif

#ifdef _WIN32
static wchar_t *pf_w(const char *s)                    /* UTF-8 -> a new wide string */
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = malloc(sizeof(wchar_t) * (n > 0 ? n : 1)); if (!w) return NULL;
    if (n <= 0) { w[0] = 0; return w; }
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n); return w;
}
static void pf_u8(const wchar_t *w, char *out, int n) { WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL); }
#define PF_SEP '\\'
#define PF_EXE ".exe"
#else
#define PF_SEP '/'
#define PF_EXE ""
#endif

static FILE *pf_fopen(const char *path, const char *mode)
{
#ifdef _WIN32
    wchar_t *p = pf_w(path), *m = pf_w(mode); FILE *f = (p && m) ? _wfopen(p, m) : NULL; free(p); free(m); return f;
#else
    return fopen(path, mode);
#endif
}
static int64_t pf_size(const char *path)              /* -1 = no such file */
{
#ifdef _WIN32
    wchar_t *p = pf_w(path); struct _stat64 st; const int r = p ? _wstat64(p, &st) : -1; free(p);
    return r == 0 && !(st.st_mode & _S_IFDIR) ? (int64_t)st.st_size : -1;
#else
    struct stat st; return stat(path, &st) == 0 && S_ISREG(st.st_mode) ? (int64_t)st.st_size : -1;
#endif
}
static bool pf_isdir(const char *path)
{
#ifdef _WIN32
    wchar_t *p = pf_w(path); const DWORD a = p ? GetFileAttributesW(p) : INVALID_FILE_ATTRIBUTES; free(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st; return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}
static void pf_mkdir(const char *path)
{
#ifdef _WIN32
    wchar_t *p = pf_w(path); if (p) CreateDirectoryW(p, NULL); free(p);
#else
    mkdir(path, 0755);
#endif
}
static bool pf_dir_has_files(const char *path)        /* a folder with at least one file in it (extracted/ already unpacked) */
{
#ifdef _WIN32
    char pat[1200]; snprintf(pat, sizeof pat, "%s\\*", path);
    wchar_t *p = pf_w(pat); WIN32_FIND_DATAW fd; HANDLE h = p ? FindFirstFileW(p, &fd) : INVALID_HANDLE_VALUE; free(p);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool any = false;
    do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { any = true; break; } } while (FindNextFileW(h, &fd));
    FindClose(h); return any;
#else
    DIR *d = opendir(path); if (!d) return false;
    bool any = false; struct dirent *e;
    while (!any && (e = readdir(d))) { if (e->d_name[0] == '.') continue; char p[1400]; snprintf(p, sizeof p, "%s/%s", path, e->d_name); any = pf_size(p) >= 0; }
    closedir(d); return any;
#endif
}
/* the zip into the game's roms/ folder: a hard link when both are on one drive (no copy, no space), else a copy */
static bool pf_link_or_copy(const char *from, const char *to)
{
#ifdef _WIN32
    wchar_t *a = pf_w(from), *b = pf_w(to); bool ok = false;
    if (a && b) ok = CreateHardLinkW(b, a, NULL) || CopyFileW(a, b, FALSE);
    free(a); free(b); return ok;
#else
    if (link(from, to) == 0) return true;
    FILE *i = fopen(from, "rb"), *o = i ? fopen(to, "wb") : NULL; bool ok = i && o;
    static char buf[1 << 16]; size_t n;
    while (ok && (n = fread(buf, 1, sizeof buf, i)) > 0) ok = fwrite(buf, 1, n, o) == n;
    if (i) fclose(i); if (o && fclose(o) != 0) ok = false;
    if (!ok) remove(to);
    return ok;
#endif
}
static void pf_fullpath(char *p, size_t n)              /* "a/b/../c" -> the plain absolute path (shown and passed to the game) */
{
#ifdef _WIN32
    wchar_t *w = pf_w(p), out[2048]; if (w && GetFullPathNameW(w, 2048, out, NULL)) pf_u8(out, p, (int)n); free(w);
#else
    char r[4096]; if (realpath(p, r)) snprintf(p, n, "%s", r);
#endif
}
static void pf_remove(const char *path)
{
#ifdef _WIN32
    wchar_t *p = pf_w(path); if (p) DeleteFileW(p); free(p);
#else
    remove(path);
#endif
}
static void pf_open_url(const char *url)
{
#ifdef _WIN32
    wchar_t *u = pf_w(url); if (u) ShellExecuteW(NULL, L"open", u, NULL, NULL, SW_SHOWNORMAL); free(u);
#else
    if (fork() == 0) { execlp("xdg-open", "xdg-open", url, (char *)NULL); _exit(127); }
#endif
}

/* ---- the folder chooser: true with the folder in out ---- */
#ifdef _WIN32
static int CALLBACK pf_browse_cb(HWND h, UINT msg, LPARAM lp, LPARAM data)
{
    (void)lp; if (msg == BFFM_INITIALIZED && data) SendMessageW(h, BFFM_SETSELECTIONW, TRUE, data);
    return 0;
}
#endif
static bool pf_pick_folder(const char *title, const char *start, char *out, size_t n)
{
#ifdef _WIN32
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    wchar_t *t = pf_w(title), *s = pf_w(start ? start : "");
    BROWSEINFOW bi; memset(&bi, 0, sizeof bi);
    bi.lpszTitle = t; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI; bi.lpfn = pf_browse_cb; bi.lParam = (LPARAM)s;
    LPITEMIDLIST id = SHBrowseForFolderW(&bi);
    bool ok = false;
    if (id) { wchar_t p[MAX_PATH * 2]; if (SHGetPathFromIDListW(id, p)) { pf_u8(p, out, (int)n); ok = true; } CoTaskMemFree(id); }
    free(t); free(s); return ok;
#else
    const char *tools[2] = { "zenity --file-selection --directory --title=\"%s\" 2>/dev/null", "kdialog --getexistingdirectory \"$HOME\" --title \"%s\" 2>/dev/null" };
    for (int k = 0; k < 2; k++) {
        char cmd[512]; snprintf(cmd, sizeof cmd, tools[k], title);
        FILE *p = popen(cmd, "r"); if (!p) continue;
        char line[1024] = ""; const bool got = fgets(line, sizeof line, p) != NULL; const int rc = pclose(p);
        if (rc == 0 && got) { line[strcspn(line, "\r\n")] = 0; if (line[0]) { snprintf(out, n, "%s", line); return true; } }
        if (rc != 127 * 256 && rc != -1 && WEXITSTATUS(rc) != 127) return false;   /* the tool ran: the player cancelled */
    }
    (void)start; return false;                                 /* neither tool: the caller asks for the path as text */
#endif
}
static bool pf_have_picker(void)
{
#ifdef _WIN32
    return true;
#else
    return system("command -v zenity >/dev/null 2>&1 || command -v kdialog >/dev/null 2>&1") == 0;
#endif
}
/* a program file (the game's .exe); true = picked */
static bool pf_pick_file(const char *title, const char *start_dir, char *out, size_t n)
{
#ifdef _WIN32
    wchar_t file[MAX_PATH * 2] = L"", *t = pf_w(title), *d = pf_w(start_dir ? start_dir : "");
    OPENFILENAMEW of; memset(&of, 0, sizeof of);
    of.lStructSize = sizeof of; of.lpstrFile = file; of.nMaxFile = MAX_PATH * 2; of.lpstrTitle = t;
    of.lpstrFilter = L"Programs (*.exe)\0*.exe\0All files\0*.*\0"; of.lpstrInitialDir = d[0] ? d : NULL;
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    const bool ok = GetOpenFileNameW(&of) != 0;
    if (ok) pf_u8(file, out, (int)n);
    free(t); free(d); return ok;
#else
    const char *tools[2] = { "zenity --file-selection --title=\"%s\" 2>/dev/null", "kdialog --getopenfilename \"$HOME\" --title \"%s\" 2>/dev/null" };
    for (int k = 0; k < 2; k++) {
        char cmd[512]; snprintf(cmd, sizeof cmd, tools[k], title);
        FILE *p = popen(cmd, "r"); if (!p) continue;
        char line[1024] = ""; const bool got = fgets(line, sizeof line, p) != NULL; const int rc = pclose(p);
        if (rc == 0 && got) { line[strcspn(line, "\r\n")] = 0; if (line[0]) { snprintf(out, n, "%s", line); return true; } }
        if (rc != 127 * 256 && rc != -1 && WEXITSTATUS(rc) != 127) return false;
    }
    (void)start_dir; return false;
#endif
}

/* ---- the games' processes ---- */
typedef struct {
#ifdef _WIN32
    HANDLE h;
#else
    pid_t pid;
#endif
    bool on;
} pf_proc;
/* start exe with its arguments (args, NULL ended) in dir, with extra environment "K=V" entries (env, NULL ended; NULL = none) */
static bool pf_spawn(pf_proc *pr, const char *exe, const char *const *args, const char *dir, const char *const *env)
{
    memset(pr, 0, sizeof *pr);
#ifdef _WIN32
    char cl[4096]; int o = snprintf(cl, sizeof cl, "\"%s\"", exe);
    for (int i = 0; args && args[i] && o < (int)sizeof cl - 4; i++)
        o += snprintf(cl + o, sizeof cl - o, strchr(args[i], ' ') ? " \"%s\"" : " %s", args[i]);
    wchar_t *wexe = pf_w(exe), *wcl = pf_w(cl), *wdir = pf_w(dir);
    for (int i = 0; env && env[i]; i++) { char k[128]; const char *eq = strchr(env[i], '='); if (!eq) continue;
        snprintf(k, sizeof k, "%.*s", (int)(eq - env[i]), env[i]); wchar_t *wk = pf_w(k), *wv = pf_w(eq + 1); SetEnvironmentVariableW(wk, wv); free(wk); free(wv); }
    STARTUPINFOW si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si;
    const BOOL ok = CreateProcessW(wexe, wcl, NULL, NULL, FALSE, 0, NULL, wdir, &si, &pi);
    for (int i = 0; env && env[i]; i++) { char k[128]; const char *eq = strchr(env[i], '='); if (!eq) continue;   /* only that game had them */
        snprintf(k, sizeof k, "%.*s", (int)(eq - env[i]), env[i]); wchar_t *wk = pf_w(k); SetEnvironmentVariableW(wk, NULL); free(wk); }
    free(wexe); free(wcl); free(wdir);
    if (!ok) return false;
    CloseHandle(pi.hThread); pr->h = pi.hProcess; pr->on = true; return true;
#else
    const pid_t p = fork();
    if (p < 0) return false;
    if (p == 0) {
        if (chdir(dir) != 0) _exit(126);
        for (int i = 0; env && env[i]; i++) putenv((char *)env[i]);
        char *argv[16]; int n = 0;
        argv[n++] = (char *)exe;
        for (int i = 0; args && args[i] && n < 15; i++) argv[n++] = (char *)args[i];
        argv[n] = NULL;
        execv(exe, argv); _exit(127);
    }
    pr->pid = p; pr->on = true; return true;
#endif
}
static bool pf_running(pf_proc *pr)                    /* false once it has ended */
{
    if (!pr->on) return false;
#ifdef _WIN32
    if (WaitForSingleObject(pr->h, 0) == WAIT_TIMEOUT) return true;
    CloseHandle(pr->h); pr->on = false; return false;
#else
    int st; const pid_t r = waitpid(pr->pid, &st, WNOHANG);
    if (r == 0) return true;
    pr->on = false; return false;
#endif
}

/* THE GAME RESTARTED ITSELF (its Esc menu's Restart, or a link restart). On Windows a game restarts by starting a new copy of its program
 * and ending the old one (engine/link_host.c link_host_relaunch), so the copy the launcher started ends while the game goes on: the
 * launcher came back over it (in borderless full screen, in front of the restarted game). When the copies it watched have ended, the
 * launcher looks for running copies of the same program and watches those instead; up to max of them. Linux restarts in place
 * (execv: the same process), so it never needs this. */
static int pf_adopt_by_exe(const char *exe, pf_proc *out, int max)
{
#ifdef _WIN32
    int n = 0; wchar_t *wexe = pf_w(exe), full[MAX_PATH * 2];
    if (!GetFullPathNameW(wexe, MAX_PATH * 2, full, NULL)) wcsncpy(full, wexe, MAX_PATH * 2 - 1);
    free(wexe);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe; pe.dwSize = sizeof pe;
    for (BOOL ok = Process32FirstW(snap, &pe); ok && n < max; ok = Process32NextW(snap, &pe)) {
        if (pe.th32ProcessID == GetCurrentProcessId()) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pe.th32ProcessID);
        if (!h) continue;
        wchar_t img[MAX_PATH * 2]; DWORD len = MAX_PATH * 2;
        if (QueryFullProcessImageNameW(h, 0, img, &len) && !_wcsicmp(img, full)) { memset(&out[n], 0, sizeof out[n]); out[n].h = h; out[n].on = true; n++; }
        else CloseHandle(h);
    }
    CloseHandle(snap);
    return n;
#else
    (void)exe; (void)out; (void)max; return 0;
#endif
}

/* ---- one HTTPS GET into a buffer (the update check): its length, or -1 ---- */
static int pf_https_get(const char *host, const char *path, char *out, int max)
{
#ifdef _WIN32
    int got = -1;
    HINTERNET s = WinHttpOpen(L"namco2x-launcher", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(L"namco2x-launcher", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return -1;
    WinHttpSetTimeouts(s, 5000, 5000, 8000, 8000);
    wchar_t *wh = pf_w(host), *wp = pf_w(path);
    HINTERNET c = WinHttpConnect(s, wh, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", wp, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    if (r && WinHttpSendRequest(r, L"Accept: application/vnd.github+json\r\n", (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)) {
        DWORD code = 0, sz = sizeof code;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
        if (code == 200) {
            got = 0; DWORD n = 0;
            while (got < max - 1 && WinHttpReadData(r, out + got, (DWORD)(max - 1 - got), &n) && n > 0) got += (int)n;
            out[got] = 0;
        }
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    free(wh); free(wp); return got;
#else
    char cmd[600]; snprintf(cmd, sizeof cmd, "curl -fsSL -m 10 -A namco2x-launcher -H 'Accept: application/vnd.github+json' 'https://%s%s' 2>/dev/null", host, path);
    FILE *p = popen(cmd, "r"); if (!p) return -1;
    int got = (int)fread(out, 1, (size_t)(max - 1), p); const int rc = pclose(p);
    if (rc != 0 || got <= 0) return -1;
    out[got] = 0; return got;
#endif
}
#endif
