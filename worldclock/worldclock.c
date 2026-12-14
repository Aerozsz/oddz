/* WorldClock - a tiny world clock desktop widget for Windows 10/11.
 * Pure Win32 + GDI, no runtime dependencies.
 *  - left-drag to move, drag any edge/corner to resize (text scales with the window)
 *  - right-click a clock: hide it / move it up or down; "Choose cities..." opens a searchable checklist
 *  - position, size and choices are remembered across restarts/reboots */
#define _WIN32_WINNT 0x0A00
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

#define MAX_CLOCKS 16
#define PAD 6            /* top/bottom padding, 96-dpi px */
#define DEF_W 240
#define DEF_ROW 46

typedef struct {
    WCHAR label[64];
    WCHAR tz[128];
    BOOL local, ok;
    DYNAMIC_TIME_ZONE_INFORMATION dtz;
} Clock;

typedef struct { const WCHAR *label, *tz; } City;

/* Windows time zone IDs (see `tzutil /l`). Empty tz = this PC's local time. */
static const City CATALOG[] = {
    {L"Local", L""},
    {L"Abu Dhabi", L"Arabian Standard Time"}, {L"Adelaide", L"Cen. Australia Standard Time"},
    {L"Amsterdam", L"W. Europe Standard Time"}, {L"Anchorage", L"Alaskan Standard Time"},
    {L"Athens", L"GTB Standard Time"}, {L"Auckland", L"New Zealand Standard Time"},
    {L"Baku", L"Azerbaijan Standard Time"}, {L"Bangkok", L"SE Asia Standard Time"},
    {L"Barcelona", L"Romance Standard Time"}, {L"Beijing", L"China Standard Time"},
    {L"Berlin", L"W. Europe Standard Time"}, {L"Bogota", L"SA Pacific Standard Time"},
    {L"Boston", L"Eastern Standard Time"}, {L"Brisbane", L"E. Australia Standard Time"},
    {L"Brussels", L"Romance Standard Time"}, {L"Bucharest", L"GTB Standard Time"},
    {L"Budapest", L"Central Europe Standard Time"}, {L"Buenos Aires", L"Argentina Standard Time"},
    {L"Cairo", L"Egypt Standard Time"}, {L"Calgary", L"Mountain Standard Time"},
    {L"Cape Town", L"South Africa Standard Time"}, {L"Caracas", L"Venezuela Standard Time"},
    {L"Casablanca", L"Morocco Standard Time"}, {L"Chicago", L"Central Standard Time"},
    {L"Copenhagen", L"Romance Standard Time"}, {L"Dakar", L"Greenwich Standard Time"},
    {L"Dallas", L"Central Standard Time"}, {L"Darwin", L"AUS Central Standard Time"},
    {L"Denver", L"Mountain Standard Time"}, {L"Dhaka", L"Bangladesh Standard Time"},
    {L"Doha", L"Arab Standard Time"}, {L"Dubai", L"Arabian Standard Time"},
    {L"Dublin", L"GMT Standard Time"}, {L"Fiji", L"Fiji Standard Time"},
    {L"Geneva", L"W. Europe Standard Time"}, {L"Guam", L"West Pacific Standard Time"},
    {L"Halifax", L"Atlantic Standard Time"}, {L"Helsinki", L"FLE Standard Time"},
    {L"Ho Chi Minh City", L"SE Asia Standard Time"}, {L"Hong Kong", L"China Standard Time"},
    {L"Honolulu", L"Hawaiian Standard Time"}, {L"Houston", L"Central Standard Time"},
    {L"Istanbul", L"Turkey Standard Time"}, {L"Jakarta", L"SE Asia Standard Time"},
    {L"Jerusalem", L"Israel Standard Time"}, {L"Johannesburg", L"South Africa Standard Time"},
    {L"Kabul", L"Afghanistan Standard Time"}, {L"Karachi", L"Pakistan Standard Time"},
    {L"Kathmandu", L"Nepal Standard Time"}, {L"Kuala Lumpur", L"Singapore Standard Time"},
    {L"Kyiv", L"FLE Standard Time"}, {L"Lagos", L"W. Central Africa Standard Time"},
    {L"Lima", L"SA Pacific Standard Time"}, {L"Lisbon", L"GMT Standard Time"},
    {L"London", L"GMT Standard Time"}, {L"Los Angeles", L"Pacific Standard Time"},
    {L"Madrid", L"Romance Standard Time"}, {L"Manila", L"Singapore Standard Time"},
    {L"Melbourne", L"AUS Eastern Standard Time"}, {L"Mexico City", L"Central Standard Time (Mexico)"},
    {L"Miami", L"Eastern Standard Time"}, {L"Milan", L"W. Europe Standard Time"},
    {L"Montreal", L"Eastern Standard Time"}, {L"Moscow", L"Russian Standard Time"},
    {L"Mumbai", L"India Standard Time"}, {L"Nairobi", L"E. Africa Standard Time"},
    {L"New Delhi", L"India Standard Time"}, {L"New York", L"Eastern Standard Time"},
    {L"Noumea", L"Central Pacific Standard Time"}, {L"Oslo", L"W. Europe Standard Time"},
    {L"Paris", L"Romance Standard Time"}, {L"Perth", L"W. Australia Standard Time"},
    {L"Phoenix", L"US Mountain Standard Time"}, {L"Prague", L"Central Europe Standard Time"},
    {L"Reykjavik", L"Greenwich Standard Time"}, {L"Rio de Janeiro", L"E. South America Standard Time"},
    {L"Riyadh", L"Arab Standard Time"}, {L"Rome", L"W. Europe Standard Time"},
    {L"San Francisco", L"Pacific Standard Time"}, {L"Santiago", L"Pacific SA Standard Time"},
    {L"Sao Paulo", L"E. South America Standard Time"}, {L"Seattle", L"Pacific Standard Time"},
    {L"Seoul", L"Korea Standard Time"}, {L"Shanghai", L"China Standard Time"},
    {L"Singapore", L"Singapore Standard Time"}, {L"St. John's", L"Newfoundland Standard Time"},
    {L"Stockholm", L"W. Europe Standard Time"}, {L"Sydney", L"AUS Eastern Standard Time"},
    {L"Taipei", L"Taipei Standard Time"}, {L"Tashkent", L"West Asia Standard Time"},
    {L"Tehran", L"Iran Standard Time"}, {L"Tokyo", L"Tokyo Standard Time"},
    {L"Toronto", L"Eastern Standard Time"}, {L"UTC", L"UTC"},
    {L"Vancouver", L"Pacific Standard Time"}, {L"Vienna", L"W. Europe Standard Time"},
    {L"Warsaw", L"Central European Standard Time"}, {L"Washington DC", L"Eastern Standard Time"},
    {L"Yangon", L"Myanmar Standard Time"}, {L"Zurich", L"W. Europe Standard Time"},
};
#define NCAT ((int)(sizeof CATALOG / sizeof CATALOG[0]))

static Clock g_clk[MAX_CLOCKS];
static int g_n;
static WCHAR g_ini[MAX_PATH], g_exe[MAX_PATH];
static FILETIME g_iniTime;
static BOOL g_top = TRUE, g_secs = FALSE, g_24 = TRUE;
static int g_alpha = 235;
static int g_w96 = DEF_W, g_row96 = DEF_ROW;   /* size in 96-dpi units (whole widget width, one row) */
static int g_cols = 1;                          /* clocks side by side: 1 or 2 */
static UINT g_dpi = 96;
static HFONT g_fTime, g_fLabel, g_fSmall;
static HWND g_wnd;
static BOOL g_inLayout;
static DWORD g_watchUntil;
static int g_menuRow = -1;
/* saved position (physical px). g_posPending: saved spot is on a monitor that wasn't
 * attached yet at startup (common right after boot) - jump there once it shows up. */
static int g_savedX = INT_MIN, g_savedY = INT_MIN;
static BOOL g_posPending;

/* cities dialog */
static HWND g_dlg, g_search, g_lv, g_hint;
static HFONT g_dlgFont;
static BOOL g_filling;
static DYNAMIC_TIME_ZONE_INFORMATION *g_tz;
static int g_ntz;
typedef struct { WCHAR label[64]; WCHAR tz[128]; } Entry;
static Entry *g_ent;
static int g_nent;

enum { ID_TOP = 1, ID_SECS, ID_24, ID_STARTUP, ID_EDIT, ID_EXIT, ID_CITIES, ID_HIDE, ID_UP, ID_DOWN, ID_COL1, ID_COL2,
       ID_OP100 = 100, ID_OP90, ID_OP80, ID_OP70, ID_OP60 };
#define WM_APP_SHOW (WM_APP + 1)
#define WM_APP_RESTORE (WM_APP + 2)
#define WM_APP_TRAY (WM_APP + 3)
static UINT g_msgTaskbarCreated;
static BOOL g_inMenu;
static NOTIFYICONDATAW g_nid;
enum { IDC_SEARCH = 200, IDC_LIST, IDC_HINT };

#define S(x) MulDiv((x), (int)g_dpi, 96)
static const WCHAR *RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

static const char DEFAULT_INI[] =
    "; WorldClock settings. Easiest way to change cities: right-click the widget > Choose cities...\r\n"
    ";\r\n"
    "; Manual format: ClockN=Label,Windows time zone ID   (N = 1..16, shown in order)\r\n"
    "; Leave the ID empty for this PC's local time. List all IDs with:  tzutil /l\r\n"
    "; Saved changes are picked up automatically.\r\n"
    "\r\n"
    "[Clocks]\r\n"
    "Clock1=Local,\r\n"
    "Clock2=New York,Eastern Standard Time\r\n"
    "Clock3=London,GMT Standard Time\r\n"
    "Clock4=Paris,Romance Standard Time\r\n"
    "Clock5=Tokyo,Tokyo Standard Time\r\n"
    "\r\n"
    "[Settings]\r\n"
    "TopMost=1\r\n"
    "Seconds=0\r\n"
    "Hour24=1\r\n"
    "Opacity=235\r\n";

static void Relayout(void);
static void UpdateRaiseTimer(void);
static void FillList(void);

/* ---------- time zones ---------- */

static void TzLoad(void) {
    if (g_tz) return;
    int cap = 160;
    g_tz = HeapAlloc(GetProcessHeap(), 0, cap * sizeof *g_tz);
    DYNAMIC_TIME_ZONE_INFORMATION d;
    for (DWORD i = 0; g_tz && EnumDynamicTimeZoneInformation(i, &d) == ERROR_SUCCESS; i++) {
        if (g_ntz == cap) {
            void *p = HeapReAlloc(GetProcessHeap(), 0, g_tz, (cap *= 2) * sizeof *g_tz);
            if (!p) break;
            g_tz = p;
        }
        g_tz[g_ntz++] = d;
    }
}

static void TzFree(void) {
    if (g_tz) HeapFree(GetProcessHeap(), 0, g_tz);
    g_tz = NULL; g_ntz = 0;
}

static const DYNAMIC_TIME_ZONE_INFORMATION *TzFind(const WCHAR *key) {
    for (int i = 0; i < g_ntz; i++)
        if (!_wcsicmp(g_tz[i].TimeZoneKeyName, key)) return &g_tz[i];
    return NULL;
}

/* ---------- config ---------- */

static void IniTime(FILETIME *ft) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (GetFileAttributesExW(g_ini, GetFileExInfoStandard, &a)) *ft = a.ftLastWriteTime;
    else ZeroMemory(ft, sizeof *ft);
}

static void Trim(WCHAR *s) {
    WCHAR *p = s; while (*p == L' ' || *p == L'\t') p++;
    if (p != s) memmove(s, p, (wcslen(p) + 1) * sizeof(WCHAR));
    size_t n = wcslen(s); while (n && (s[n-1] == L' ' || s[n-1] == L'\t')) s[--n] = 0;
}

static BOOL WriteDefaultIni(void) {
    HANDLE f = CreateFileW(g_ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    /* UTF-16LE with BOM so the profile API keeps it Unicode */
    static WCHAR buf[sizeof DEFAULT_INI + 1];
    DWORD w;
    int n = MultiByteToWideChar(CP_UTF8, 0, DEFAULT_INI, -1, buf + 1, sizeof DEFAULT_INI);
    buf[0] = 0xFEFF;
    BOOL ok = WriteFile(f, buf, (DWORD)n * sizeof(WCHAR), &w, NULL); /* BOM + text, no NUL */
    CloseHandle(f);
    return ok;
}

/* Portable mode if WorldClock.ini sits next to the exe (and is writable) or the exe folder is
 * writable; otherwise %APPDATA%\WorldClock\WorldClock.ini. Either way settings always save. */
static void PickIniPath(void) {
    WCHAR local[MAX_PATH];
    lstrcpyW(local, g_exe);
    WCHAR *dot = wcsrchr(local, L'.'); if (dot) *dot = 0;
    lstrcatW(local, L".ini");

    HANDLE f = CreateFileW(local, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); lstrcpyW(g_ini, local); return; }
    if (GetFileAttributesW(local) == INVALID_FILE_ATTRIBUTES) {
        lstrcpyW(g_ini, local);
        if (WriteDefaultIni()) return;
    }
    WCHAR appdata[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, appdata))) {
        PathAppendW(appdata, L"WorldClock");
        CreateDirectoryW(appdata, NULL);
        PathAppendW(appdata, L"WorldClock.ini");
        lstrcpyW(g_ini, appdata);
    } else lstrcpyW(g_ini, local);
}

static int IniInt(const WCHAR *k, int def) {
    WCHAR b[24];
    GetPrivateProfileStringW(L"Settings", k, L"", b, 24, g_ini);
    Trim(b);
    return b[0] ? _wtoi(b) : def;   /* _wtoi handles negatives (monitors left/above primary) */
}

static void LoadConfig(void) {
    if (GetFileAttributesW(g_ini) == INVALID_FILE_ATTRIBUTES) WriteDefaultIni();
    g_top   = IniInt(L"TopMost", 1) != 0;
    g_secs  = IniInt(L"Seconds", 0) != 0;
    g_24    = IniInt(L"Hour24", 1) != 0;
    g_alpha = IniInt(L"Opacity", 235);
    if (g_alpha < 60) g_alpha = 60;
    if (g_alpha > 255) g_alpha = 255;
    g_w96   = IniInt(L"Width", DEF_W);
    g_row96 = IniInt(L"RowHeight", DEF_ROW);
    g_cols  = IniInt(L"Columns", 1) == 2 ? 2 : 1;
    if (g_w96 < 150) g_w96 = 150;
    if (g_w96 > 4000) g_w96 = 4000;
    if (g_row96 < 28) g_row96 = 28;
    if (g_row96 > 200) g_row96 = 200;

    BOOL had = g_tz != NULL;
    TzLoad();
    g_n = 0;
    for (int i = 1; i <= MAX_CLOCKS; i++) {
        WCHAR k[16], v[256];
        swprintf(k, 16, L"Clock%d", i);
        if (!GetPrivateProfileStringW(L"Clocks", k, L"", v, 256, g_ini)) continue;
        Clock *c = &g_clk[g_n];
        ZeroMemory(c, sizeof *c);
        WCHAR *comma = wcschr(v, L',');
        if (comma) { *comma = 0; lstrcpynW(c->tz, comma + 1, 128); }
        lstrcpynW(c->label, v, 64);
        Trim(c->label); Trim(c->tz);
        if (!c->label[0]) continue;
        if (!c->tz[0]) c->local = c->ok = TRUE;
        else {
            const DYNAMIC_TIME_ZONE_INFORMATION *d = TzFind(c->tz);
            if (d) { c->dtz = *d; c->ok = TRUE; }
        }
        g_n++;
    }
    if (!had) TzFree();
    IniTime(&g_iniTime);
}

static void SaveInt(const WCHAR *k, int v) {
    WCHAR b[16]; swprintf(b, 16, L"%d", v);
    WritePrivateProfileStringW(L"Settings", k, b, g_ini);
    IniTime(&g_iniTime);
}

static void SaveClocks(void) {
    static WCHAR buf[MAX_CLOCKS * 200 + 2];
    WCHAR *p = buf;
    for (int i = 0; i < g_n; i++)
        p += swprintf(p, 200, L"Clock%d=%ls,%ls", i + 1, g_clk[i].label, g_clk[i].tz) + 1;
    *p++ = 0; *p = 0;
    WritePrivateProfileSectionW(L"Clocks", buf, g_ini);
    IniTime(&g_iniTime);
}

static void SavePos(void) {
    RECT r; GetWindowRect(g_wnd, &r);
    g_savedX = r.left; g_savedY = r.top; g_posPending = FALSE;
    SaveInt(L"X", r.left); SaveInt(L"Y", r.top);
}

static void SaveSize(void) { SaveInt(L"Width", g_w96); SaveInt(L"RowHeight", g_row96); }

static BOOL StartupEnabled(void) {
    HKEY k; BOOL r = FALSE;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        r = RegQueryValueExW(k, L"WorldClock", NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    return r;
}

static void SetStartup(BOOL on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on) {
        WCHAR v[MAX_PATH + 4]; swprintf(v, MAX_PATH + 4, L"\"%ls\"", g_exe);
        RegSetValueExW(k, L"WorldClock", 0, REG_SZ, (BYTE *)v, (DWORD)(wcslen(v) + 1) * sizeof(WCHAR));
    } else RegDeleteValueW(k, L"WorldClock");
    RegCloseKey(k);
}

/* ---------- clock list helpers ---------- */

static BOOL SameClock(const WCHAR *label, const WCHAR *tz, const Clock *c) {
    if (!tz[0] || !c->tz[0]) return !tz[0] && !c->tz[0];
    return !_wcsicmp(tz, c->tz) && !_wcsicmp(label, c->label);
}

static int FindClock(const WCHAR *label, const WCHAR *tz) {
    for (int i = 0; i < g_n; i++) if (SameClock(label, tz, &g_clk[i])) return i;
    return -1;
}

static void ClocksChanged(void) {
    SaveClocks();
    Relayout();
    if (g_dlg) FillList();
}

static BOOL AddClock(const WCHAR *label, const WCHAR *tz) {
    if (g_n >= MAX_CLOCKS || FindClock(label, tz) >= 0) return FALSE;
    Clock *c = &g_clk[g_n];
    ZeroMemory(c, sizeof *c);
    lstrcpynW(c->label, label, 64);
    lstrcpynW(c->tz, tz, 128);
    if (!tz[0]) c->local = c->ok = TRUE;
    else {
        BOOL had = g_tz != NULL;
        TzLoad();
        const DYNAMIC_TIME_ZONE_INFORMATION *d = TzFind(tz);
        if (d) { c->dtz = *d; c->ok = TRUE; }
        if (!had) TzFree();
    }
    g_n++;
    return TRUE;
}

static void RemoveClock(int i) {
    if (i < 0 || i >= g_n) return;
    memmove(&g_clk[i], &g_clk[i + 1], (g_n - i - 1) * sizeof(Clock));
    g_n--;
}

/* ---------- widget layout / drawing ---------- */

static int Rows(void) { int n = g_n ? g_n : 1; return (n + g_cols - 1) / g_cols; }

static HFONT MkFont(double px, int weight) {
    int h = (int)(px * g_dpi / 96.0 + 0.5);
    if (h < 6) h = 6;
    return CreateFontW(-h, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static void MakeFonts(void) {
    if (g_fTime) { DeleteObject(g_fTime); DeleteObject(g_fLabel); DeleteObject(g_fSmall); }
    double k = g_row96 / (double)DEF_ROW, kw = g_w96 / (200.0 * g_cols);
    if (kw < k) k = kw;
    if (k < 0.6) k = 0.6;
    g_fTime = MkFont(24 * k, FW_SEMIBOLD);
    g_fLabel = MkFont(15 * k, FW_SEMIBOLD);
    g_fSmall = MkFont(12.5 * k, FW_NORMAL);
}

static void ApplyShape(int w, int h) {
    SetWindowRgn(g_wnd, CreateRoundRectRgn(0, 0, w + 1, h + 1, S(14), S(14)), TRUE);
}

static void Relayout(void) {
    int w = S(g_w96), h = S(2 * PAD + Rows() * g_row96);
    RECT wr; GetWindowRect(g_wnd, &wr);
    int x = wr.left, y = wr.top;
    if (!g_posPending) {   /* keep fully on screen when it grows */
        MONITORINFO mi = { sizeof mi };
        GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi);
        if (y + h > mi.rcMonitor.bottom) y = mi.rcMonitor.bottom - h;
        if (x + w > mi.rcMonitor.right) x = mi.rcMonitor.right - w;
        if (y < mi.rcMonitor.top) y = mi.rcMonitor.top;
        if (x < mi.rcMonitor.left) x = mi.rcMonitor.left;
    }
    g_inLayout = TRUE;
    SetWindowPos(g_wnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    g_inLayout = FALSE;
    ApplyShape(w, h);
    MakeFonts();
    SetLayeredWindowAttributes(g_wnd, 0, (BYTE)g_alpha, LWA_ALPHA);
    InvalidateRect(g_wnd, NULL, FALSE);
    UpdateRaiseTimer();
}

static ULONGLONG Minutes(const SYSTEMTIME *st) {
    FILETIME ft; SystemTimeToFileTime(st, &ft);
    return (((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / 600000000ULL;
}

static void FormatTime(const SYSTEMTIME *t, BOOL secs, WCHAR *out, int n) {
    int h = t->wHour;
    if (g_24) {
        if (secs) swprintf(out, n, L"%02d:%02d:%02d", h, t->wMinute, t->wSecond);
        else      swprintf(out, n, L"%02d:%02d", h, t->wMinute);
    } else {
        int h12 = h % 12 ? h % 12 : 12;
        const WCHAR *ap = h < 12 ? L"AM" : L"PM";
        if (secs) swprintf(out, n, L"%d:%02d:%02d %ls", h12, t->wMinute, t->wSecond, ap);
        else      swprintf(out, n, L"%d:%02d %ls", h12, t->wMinute, ap);
    }
}

static void FormatOffset(LONGLONG diff, WCHAR *out, int n) {   /* "+5h", "-3:30h" */
    LONGLONG a = diff < 0 ? -diff : diff;
    WCHAR sign = diff < 0 ? L'-' : L'+';
    if (a % 60) swprintf(out, n, L"%lc%lld:%02lldh", sign, a / 60, a % 60);
    else        swprintf(out, n, L"%lc%lldh", sign, a / 60);
}

static void Paint(HDC hdc, RECT rc) {
    HBRUSH bg = CreateSolidBrush(RGB(22, 24, 29));
    FillRect(hdc, &rc, bg); DeleteObject(bg);
    SetBkMode(hdc, TRANSPARENT);

    SYSTEMTIME utc, loc;
    GetSystemTime(&utc);
    SystemTimeToTzSpecificLocalTime(NULL, &utc, &loc);
    LONGLONG locMin = (LONGLONG)Minutes(&loc);

    HPEN sep = CreatePen(PS_SOLID, 1, RGB(42, 45, 53));
    HGDIOBJ oldPen = SelectObject(hdc, sep);
    double rowpx = (rc.bottom - 2 * S(PAD)) / (double)Rows();
    double colpx = rc.right / (double)g_cols;
    int mx = S(14);

    if (g_cols == 2 && g_n > 1) {   /* vertical divider between the two columns */
        int vx = (int)colpx, last = g_n % 2 ? S(PAD) + (int)((Rows() - 1) * rowpx) : rc.bottom - S(PAD);
        MoveToEx(hdc, vx, S(PAD) + S(6), NULL); LineTo(hdc, vx, last - S(6) > S(PAD) + S(6) ? last - S(6) : last);
    }

    if (!g_n) {
        RECT r = rc;
        SelectObject(hdc, g_fSmall);
        SetTextColor(hdc, RGB(170, 177, 192));
        DrawTextW(hdc, L"No cities \x2014 right-click \x203A Choose cities\x2026", -1, &r,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    for (int i = 0; i < g_n; i++) {
        Clock *c = &g_clk[i];
        int ri = i / g_cols, ci = i % g_cols;
        int top = S(PAD) + (int)(ri * rowpx), bot = S(PAD) + (int)((ri + 1) * rowpx);
        int cl = (int)(ci * colpx), cr = (int)((ci + 1) * colpx);
        RECT row = { cl + mx, top, cr - mx, bot };
        if (ri) { MoveToEx(hdc, cl + S(12), top, NULL); LineTo(hdc, cr - S(12), top); }

        SYSTEMTIME t = loc;
        if (!c->local && c->ok) SystemTimeToTzSpecificLocalTimeEx(&c->dtz, &utc, &t);

        WCHAR time[32], sub[96], date[48], off[24];
        if (!c->ok) { lstrcpyW(time, L"--:--"); lstrcpyW(sub, L"unknown time zone ID"); }
        else {
            FormatTime(&t, g_secs, time, 32);
            GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &t, L"ddd d MMM", date, 48, NULL);
            LONGLONG diff = (LONGLONG)Minutes(&t) - locMin;
            if (c->local || diff == 0) lstrcpynW(sub, date, 96);
            else { FormatOffset(diff, off, 24); swprintf(sub, 96, L"%ls  \x00B7  %ls", date, off); }
        }
        BOOL night = c->ok && (t.wHour < 7 || t.wHour >= 20);

        SelectObject(hdc, g_fTime);
        SIZE ts; GetTextExtentPoint32W(hdc, time, (int)wcslen(time), &ts);
        SetTextColor(hdc, night ? RGB(120, 150, 215) : RGB(255, 255, 255));
        RECT r = row;
        DrawTextW(hdc, time, -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        int textRight = row.right - ts.cx - S(8);
        r = row; r.right = textRight; r.top = top + (int)(rowpx * 0.13);
        SelectObject(hdc, g_fLabel);
        SetTextColor(hdc, RGB(236, 238, 242));
        DrawTextW(hdc, c->label, -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        r = row; r.right = textRight; r.top = top + (int)(rowpx * 0.54);
        SelectObject(hdc, g_fSmall);
        SetTextColor(hdc, c->ok ? RGB(170, 177, 192) : RGB(230, 110, 100));
        DrawTextW(hdc, sub, -1, &r, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    SelectObject(hdc, oldPen); DeleteObject(sep);
}

static void Schedule(void) {
    SYSTEMTIME st; GetSystemTime(&st);
    UINT ms = g_secs ? 1000u - st.wMilliseconds : (60u - st.wSecond) * 1000u - st.wMilliseconds;
    SetTimer(g_wnd, 1, ms + 20, NULL);
}

static int ClockAt(int x, int y) {
    RECT rc; GetClientRect(g_wnd, &rc);
    double rowpx = (rc.bottom - 2 * S(PAD)) / (double)Rows();
    int r = (int)((y - S(PAD)) / rowpx), c = x * g_cols / (rc.right ? rc.right : 1);
    if (c < 0) c = 0;
    if (c >= g_cols) c = g_cols - 1;
    int i = r * g_cols + c;
    return (g_n && y >= S(PAD) && r >= 0 && i < g_n) ? i : -1;
}

/* ---------- cities dialog ---------- */

static int CmpEntry(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    if (!x->tz[0] != !y->tz[0]) return x->tz[0] ? 1 : -1;   /* Local first */
    return lstrcmpiW(x->label, y->label);
}

static void BuildEntries(void) {
    g_ent = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (NCAT + MAX_CLOCKS) * sizeof(Entry));
    g_nent = 0;
    if (!g_ent) return;
    for (int i = 0; i < NCAT; i++) {
        lstrcpynW(g_ent[g_nent].label, CATALOG[i].label, 64);
        lstrcpynW(g_ent[g_nent].tz, CATALOG[i].tz, 128);
        g_nent++;
    }
    for (int i = 0; i < g_n; i++) {   /* custom clocks from the ini */
        BOOL found = FALSE;
        for (int j = 0; j < NCAT && !found; j++) found = SameClock(CATALOG[j].label, CATALOG[j].tz, &g_clk[i]);
        if (!found) {
            lstrcpynW(g_ent[g_nent].label, g_clk[i].label, 64);
            lstrcpynW(g_ent[g_nent].tz, g_clk[i].tz, 128);
            g_nent++;
        }
    }
    qsort(g_ent, g_nent, sizeof(Entry), CmpEntry);
}

static void UpdateHint(void) {
    WCHAR b[160];
    swprintf(b, 160, L"%d of %d shown.  Tip: right-click a clock on the widget to hide or reorder it.",
             g_n, MAX_CLOCKS);
    SetWindowTextW(g_hint, b);
}

static void FillList(void) {
    if (!g_lv) return;
    WCHAR q[64]; GetWindowTextW(g_search, q, 64); Trim(q);
    SYSTEMTIME utc, loc; GetSystemTime(&utc);
    SystemTimeToTzSpecificLocalTime(NULL, &utc, &loc);
    LONGLONG utcMin = (LONGLONG)Minutes(&utc);
    int sel = ListView_GetNextItem(g_lv, -1, LVNI_SELECTED), top = ListView_GetTopIndex(g_lv);

    g_filling = TRUE;
    SendMessageW(g_lv, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_lv);
    int row = 0;
    for (int i = 0; i < g_nent; i++) {
        Entry *e = &g_ent[i];
        const WCHAR *shown = e->tz[0] ? e->label : L"Local (this PC)";
        if (q[0] && !StrStrIW(shown, q) && !StrStrIW(e->tz, q)) continue;

        WCHAR now[64], tm[32], off[24];
        SYSTEMTIME t = loc;
        BOOL ok = TRUE;
        if (e->tz[0]) {
            const DYNAMIC_TIME_ZONE_INFORMATION *d = TzFind(e->tz);
            ok = d && SystemTimeToTzSpecificLocalTimeEx(d, &utc, &t);
        }
        if (ok) {
            FormatTime(&t, FALSE, tm, 32);
            LONGLONG diff = (LONGLONG)Minutes(&t) - utcMin;
            if (diff) { FormatOffset(diff, off, 24); off[wcslen(off) - 1] = 0; }   /* drop trailing 'h' */
            swprintf(now, 64, L"%ls    UTC%ls", tm, diff ? off : L"");
        } else lstrcpyW(now, L"not available");

        LVITEMW it = { 0 };
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.iItem = row;
        it.pszText = (WCHAR *)shown;
        it.lParam = i;
        int r = ListView_InsertItem(g_lv, &it);
        ListView_SetItemText(g_lv, r, 1, now);
        ListView_SetCheckState(g_lv, r, FindClock(e->label, e->tz) >= 0);
        row++;
    }
    if (sel >= 0 && sel < row) ListView_SetItemState(g_lv, sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    if (top > 0 && top < row) ListView_EnsureVisible(g_lv, row - 1, FALSE), ListView_EnsureVisible(g_lv, top, FALSE);
    SendMessageW(g_lv, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_lv, NULL, TRUE);
    g_filling = FALSE;
    UpdateHint();
}

static void DlgFonts(HWND h) {
    if (g_dlgFont) DeleteObject(g_dlgFont);
    NONCLIENTMETRICSW ncm = { sizeof ncm };
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, GetDpiForWindow(h));
    g_dlgFont = CreateFontIndirectW(&ncm.lfMessageFont);
    HWND kids[] = { g_search, g_lv, g_hint, GetDlgItem(h, IDOK) };
    for (int i = 0; i < 4; i++) SendMessageW(kids[i], WM_SETFONT, (WPARAM)g_dlgFont, TRUE);
}

static void DlgLayout(HWND h) {
    UINT dpi = GetDpiForWindow(h);
    #define D(x) MulDiv((x), (int)dpi, 96)
    RECT rc; GetClientRect(h, &rc);
    int m = D(10), W = rc.right - 2 * m, bh = D(28), eh = D(26);
    MoveWindow(g_search, m, m, W, eh, TRUE);
    int lt = m + eh + D(8), lb = rc.bottom - m - bh - D(8);
    MoveWindow(g_lv, m, lt, W, lb - lt, TRUE);
    MoveWindow(g_hint, m, rc.bottom - m - bh, W - D(90), bh, TRUE);
    MoveWindow(GetDlgItem(h, IDOK), rc.right - m - D(80), rc.bottom - m - bh, D(80), bh, TRUE);
    int c1 = D(150);
    RECT lr; GetClientRect(g_lv, &lr);
    ListView_SetColumnWidth(g_lv, 1, c1);
    ListView_SetColumnWidth(g_lv, 0, lr.right - c1 > D(80) ? lr.right - c1 : D(80));
    #undef D
}

static void ToggleRow(int r, BOOL on) {
    LVITEMW it = { 0 };
    it.mask = LVIF_PARAM; it.iItem = r;
    if (!ListView_GetItem(g_lv, &it)) return;
    Entry *e = &g_ent[it.lParam];
    int idx = FindClock(e->label, e->tz);
    if (on && idx < 0) {
        if (!AddClock(e->tz[0] ? e->label : L"Local", e->tz)) {
            MessageBeep(MB_ICONWARNING);
            g_filling = TRUE; ListView_SetCheckState(g_lv, r, FALSE); g_filling = FALSE;
            return;
        }
    } else if (!on && idx >= 0) {
        RemoveClock(idx);
        if (!e->tz[0]) while ((idx = FindClock(L"", L"")) >= 0) RemoveClock(idx);
    } else return;
    SaveClocks();
    Relayout();
    UpdateHint();
}

static LRESULT CALLBACK CitiesProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HINSTANCE inst = ((CREATESTRUCTW *)lp)->hInstance;
        g_search = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                   0, 0, 10, 10, h, (HMENU)IDC_SEARCH, inst, NULL);
        SendMessageW(g_search, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search a city or time zone\x2026");
        g_lv = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_REPORT |
                               LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                               0, 0, 10, 10, h, (HMENU)IDC_LIST, inst, NULL);
        ListView_SetExtendedListViewStyle(g_lv, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        SetWindowTheme(g_lv, L"Explorer", NULL);
        LVCOLUMNW col = { 0 };
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.cx = 100; col.pszText = L"City";      ListView_InsertColumn(g_lv, 0, &col);
        col.pszText = L"Time now";                ListView_InsertColumn(g_lv, 1, &col);
        g_hint = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS,
                                 0, 0, 10, 10, h, (HMENU)IDC_HINT, inst, NULL);
        CreateWindowExW(0, L"BUTTON", L"Done", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                        0, 0, 10, 10, h, (HMENU)IDOK, inst, NULL);
        DlgFonts(h);
        return 0;
    }
    case WM_SIZE: DlgLayout(h); return 0;
    case WM_GETMINMAXINFO: {
        UINT dpi = GetDpiForWindow(h);
        ((MINMAXINFO *)lp)->ptMinTrackSize.x = MulDiv(340, (int)dpi, 96);
        ((MINMAXINFO *)lp)->ptMinTrackSize.y = MulDiv(300, (int)dpi, 96);
        return 0;
    }
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        DlgFonts(h); DlgLayout(h);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, GetSysColor(COLOR_GRAYTEXT));
        SetBkColor((HDC)wp, GetSysColor(COLOR_WINDOW));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_SEARCH && HIWORD(wp) == EN_CHANGE) { FillList(); return 0; }
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) { DestroyWindow(h); return 0; }
        break;
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->hwndFrom != g_lv) break;
        if (nh->code == LVN_ITEMCHANGED && !g_filling) {
            NMLISTVIEW *nm = (NMLISTVIEW *)lp;
            if ((nm->uChanged & LVIF_STATE) && ((nm->uNewState ^ nm->uOldState) & LVIS_STATEIMAGEMASK) &&
                (nm->uOldState & LVIS_STATEIMAGEMASK))
                ToggleRow(nm->iItem, ((nm->uNewState & LVIS_STATEIMAGEMASK) >> 12) == 2);
        } else if (nh->code == NM_CLICK) {   /* clicking anywhere on the row toggles it */
            NMITEMACTIVATE *ia = (NMITEMACTIVATE *)lp;
            LVHITTESTINFO ht = { 0 };
            ht.pt = ia->ptAction;
            ListView_SubItemHitTest(g_lv, &ht);
            if (ht.iItem >= 0 && !(ht.flags & LVHT_ONITEMSTATEICON))
                ListView_SetCheckState(g_lv, ht.iItem, !ListView_GetCheckState(g_lv, ht.iItem));
        }
        return 0;
    }
    case WM_DESTROY:
        g_dlg = g_search = g_lv = g_hint = NULL;
        if (g_dlgFont) DeleteObject(g_dlgFont);
        g_dlgFont = NULL;
        if (g_ent) HeapFree(GetProcessHeap(), 0, g_ent);
        g_ent = NULL; g_nent = 0;
        TzFree();
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void OpenCities(void) {
    if (g_dlg) { ShowWindow(g_dlg, SW_SHOWNORMAL); SetForegroundWindow(g_dlg); return; }
    TzLoad();
    BuildEntries();
    HINSTANCE inst = GetModuleHandleW(NULL);
    static BOOL reg;
    if (!reg) {
        WNDCLASSW wc = { 0 };
        wc.lpfnWndProc = CitiesProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"WorldClockCities";
        reg = RegisterClassW(&wc) != 0;
    }
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi);
    int w = S(420), h = S(540);
    if (h > mi.rcWork.bottom - mi.rcWork.top) h = mi.rcWork.bottom - mi.rcWork.top;
    int x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2;
    int y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2;
    g_dlg = CreateWindowExW(WS_EX_APPWINDOW, L"WorldClockCities", L"World Clock \x2014 Choose cities",
                            WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX, x, y, w, h, g_wnd, NULL, inst, NULL);
    if (!g_dlg) return;
    FillList();
    ShowWindow(g_dlg, SW_SHOWNORMAL);
    SetForegroundWindow(g_dlg);
    SetFocus(g_search);
}

/* ---------- widget window ---------- */

/* ---------- staying visible ---------- */

/* Is the widget (partly) over the taskbar, i.e. outside its monitor's work area? */
static BOOL OverTaskbar(void) {
    RECT wr; GetWindowRect(g_wnd, &wr);
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi);
    return wr.left < mi.rcWork.left || wr.top < mi.rcWork.top ||
           wr.right > mi.rcWork.right || wr.bottom > mi.rcWork.bottom;
}

/* Clicking the taskbar raises it above other always-on-top windows, which hid the widget
 * when it sits over the taskbar. Put it back on top - but never over Start/search/menus. */
static void Raise(void) {
    if (!g_top || g_inMenu || !IsWindowVisible(g_wnd)) return;
    HWND fg = GetForegroundWindow();
    WCHAR cls[64] = L"";
    if (fg) GetClassNameW(fg, cls, 64);
    if (!lstrcmpW(cls, L"Windows.UI.Core.CoreWindow") || !lstrcmpW(cls, L"#32768") ||
        !lstrcmpW(cls, L"XamlExplorerHostIslandWindow") || !lstrcmpW(cls, L"NotifyIconOverflowWindow") ||
        !lstrcmpW(cls, L"TopLevelWindowForOverflowXamlIsland"))
        return;
    SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* While over the taskbar, re-check once a second (catches hover/peek raises too). */
static void UpdateRaiseTimer(void) {
    if (g_top && OverTaskbar()) SetTimer(g_wnd, 3, 1000, NULL);
    else KillTimer(g_wnd, 3);
}

static void CALLBACK OnForeground(HWINEVENTHOOK hk, DWORD ev, HWND w, LONG o, LONG c, DWORD t, DWORD ms) {
    (void)hk; (void)ev; (void)w; (void)o; (void)c; (void)t; (void)ms;
    if (g_top && g_wnd) SetTimer(g_wnd, 4, 200, NULL);   /* let the shell finish its own z-order change */
}

static void AddTray(void) {
    ZeroMemory(&g_nid, sizeof g_nid);
    g_nid.cbSize = sizeof g_nid;
    g_nid.hWnd = g_wnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_APP_TRAY;
    if (FAILED(LoadIconMetric(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), LIM_SMALL, &g_nid.hIcon)))
        g_nid.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1));
    lstrcpynW(g_nid.szTip, L"World Clock  14 click to show", 128);
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void ShowMenu(HWND h, int x, int y, int row) {
    HMENU m = CreatePopupMenu(), op = CreatePopupMenu();
    static const int ops[] = { 255, 230, 205, 180, 155 };
    static const WCHAR *opn[] = { L"100%", L"90%", L"80%", L"70%", L"60%" };
    for (int i = 0; i < 5; i++) {
        BOOL cur = g_alpha >= ops[i] - 12 && g_alpha <= ops[i] + 12;
        AppendMenuW(op, MF_STRING | (cur ? MF_CHECKED : 0), ID_OP100 + i, opn[i]);
    }
    g_menuRow = row;
    if (row >= 0) {
        WCHAR b[96]; swprintf(b, 96, L"Hide \x201C%ls\x201D", g_clk[row].label);
        AppendMenuW(m, MF_STRING, ID_HIDE, b);
        AppendMenuW(m, MF_STRING | (row == 0 ? MF_GRAYED : 0), ID_UP, g_cols == 2 ? L"Move left" : L"Move up");
        AppendMenuW(m, MF_STRING | (row == g_n - 1 ? MF_GRAYED : 0), ID_DOWN, g_cols == 2 ? L"Move right" : L"Move down");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    }
    AppendMenuW(m, MF_STRING, ID_CITIES, L"Choose cities\x2026");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (g_top ? MF_CHECKED : 0), ID_TOP, L"Always on top");
    AppendMenuW(m, MF_STRING | (g_secs ? MF_CHECKED : 0), ID_SECS, L"Show seconds");
    AppendMenuW(m, MF_STRING | (g_24 ? MF_CHECKED : 0), ID_24, L"24-hour clock");
    HMENU lay = CreatePopupMenu();
    AppendMenuW(lay, MF_STRING | (g_cols == 1 ? MF_CHECKED : 0), ID_COL1, L"1 clock per row");
    AppendMenuW(lay, MF_STRING | (g_cols == 2 ? MF_CHECKED : 0), ID_COL2, L"2 clocks side by side");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)lay, L"Layout");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)op, L"Opacity");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (StartupEnabled() ? MF_CHECKED : 0), ID_STARTUP, L"Start with Windows");
    AppendMenuW(m, MF_STRING, ID_EDIT, L"Open settings file");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, ID_EXIT, L"Exit");
    SetForegroundWindow(h);
    g_inMenu = TRUE;
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, 0, h, NULL);
    g_inMenu = FALSE;
    PostMessageW(h, WM_NULL, 0, 0);
    DestroyMenu(m);
    row = g_menuRow;
    switch (cmd) {
    case ID_HIDE: if (row >= 0 && row < g_n) { RemoveClock(row); ClocksChanged(); } break;
    case ID_UP: case ID_DOWN: {
        int j = cmd == ID_UP ? row - 1 : row + 1;
        if (row >= 0 && row < g_n && j >= 0 && j < g_n) {
            Clock t = g_clk[row]; g_clk[row] = g_clk[j]; g_clk[j] = t;
            SaveClocks(); InvalidateRect(h, NULL, FALSE);
        }
        break;
    }
    case ID_CITIES: OpenCities(); break;
    case ID_COL1: case ID_COL2: {
        int nc = cmd == ID_COL2 ? 2 : 1;
        if (nc != g_cols) {   /* keep each clock the same size: widen/narrow the widget */
            g_w96 = g_w96 * nc / g_cols;
            if (g_w96 < 150) g_w96 = 150;
            g_cols = nc;
            SaveInt(L"Columns", g_cols);
            Relayout();
            SavePos(); SaveSize();
        }
        break;
    }
    case ID_TOP: g_top = !g_top; SaveInt(L"TopMost", g_top);
        SetWindowPos(h, g_top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        UpdateRaiseTimer(); break;
    case ID_SECS: g_secs = !g_secs; SaveInt(L"Seconds", g_secs); InvalidateRect(h, NULL, FALSE); Schedule(); break;
    case ID_24: g_24 = !g_24; SaveInt(L"Hour24", g_24); InvalidateRect(h, NULL, FALSE); if (g_dlg) FillList(); break;
    case ID_STARTUP: SetStartup(!StartupEnabled()); break;
    case ID_EDIT:
        ShellExecuteW(NULL, L"open", L"notepad.exe", g_ini, NULL, SW_SHOWNORMAL);
        g_watchUntil = GetTickCount() + 15 * 60 * 1000;
        SetTimer(h, 2, 1500, NULL);
        break;
    case ID_EXIT: DestroyWindow(h); break;
    default:
        if (cmd >= ID_OP100 && cmd <= ID_OP60) {
            g_alpha = ops[cmd - ID_OP100]; SaveInt(L"Opacity", g_alpha);
            SetLayeredWindowAttributes(h, 0, (BYTE)g_alpha, LWA_ALPHA);
        }
    }
}

static BOOL OnAMonitor(int x, int y) {
    POINT a = { x + S(20), y + S(10) };
    return MonitorFromPoint(a, MONITOR_DEFAULTTONULL) != NULL;
}

static void PlaceInitially(void) {
    int x = IniInt(L"X", INT_MIN), y = IniInt(L"Y", INT_MIN);
    g_savedX = x; g_savedY = y;
    if (x != INT_MIN && y != INT_MIN && OnAMonitor(x, y)) {
        SetWindowPos(g_wnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    /* first run, or the saved monitor isn't there (yet): show top-right of the main screen,
     * but keep the saved position so it's restored when that monitor appears */
    g_posPending = x != INT_MIN && y != INT_MIN;
    RECT work; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    SetWindowPos(g_wnd, NULL, work.right - S(g_w96) - S(24), work.top + S(24), 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void RetryPendingPos(void) {
    if (g_posPending && OnAMonitor(g_savedX, g_savedY)) {
        g_posPending = FALSE;
        SetWindowPos(g_wnd, NULL, g_savedX, g_savedY, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        Relayout();
    }
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_msgTaskbarCreated && msg) { AddTray(); return 0; }   /* Explorer restarted */
    switch (msg) {
    case WM_APP_TRAY:
        if (lp == WM_LBUTTONUP) SendMessageW(h, WM_APP_SHOW, 0, 0);
        else if (lp == WM_RBUTTONUP) { POINT p; GetCursorPos(&p); ShowMenu(h, p.x, p.y, -1); }
        return 0;
    case WM_NCCALCSIZE:
        if (wp) return 0;   /* whole window is client area (no frame) while still resizable */
        break;
    case WM_NCHITTEST: {
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        RECT r; GetWindowRect(h, &r);
        int b = S(7), c = S(16);
        BOOL L = p.x < r.left + b, R = p.x >= r.right - b, T = p.y < r.top + b, B = p.y >= r.bottom - b;
        if (p.x >= r.right - c && p.y >= r.bottom - c) return HTBOTTOMRIGHT;
        if (T && L) return HTTOPLEFT;
        if (T && R) return HTTOPRIGHT;
        if (B && L) return HTBOTTOMLEFT;
        if (L) return HTLEFT;
        if (R) return HTRIGHT;
        if (T) return HTTOP;
        if (B) return HTBOTTOM;
        return HTCLIENT;
    }
    case WM_NCRBUTTONUP: {   /* right-click on the resize border still opens the menu */
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) }, cp = p;
        ScreenToClient(h, &cp);
        ShowMenu(h, p.x, p.y, ClockAt(cp.x, cp.y));
        return 0;
    }
    case WM_NCACTIVATE: return TRUE;
    case WM_NCPAINT: return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(150 * g_cols);
        mm->ptMinTrackSize.y = S(2 * PAD + Rows() * 28);
        mm->ptMaxTrackSize.y = S(2 * PAD + Rows() * 200);
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_MINIMIZE || (wp & 0xFFF0) == SC_MAXIMIZE) return 0;
        break;
    case WM_APP_RESTORE:
        if (IsIconic(h) || IsZoomed(h)) ShowWindow(h, SW_SHOWNOACTIVATE), ShowWindow(h, SW_RESTORE);
        return 0;
    case WM_APP_SHOW: {   /* sent by a second launch: make sure the widget is visible */
        if (IsIconic(h) || IsZoomed(h)) ShowWindow(h, SW_RESTORE);
        ShowWindow(h, SW_SHOWNOACTIVATE);
        RECT r; GetWindowRect(h, &r);
        if (!OnAMonitor(r.left, r.top)) { g_posPending = FALSE; PlaceInitially(); }
        Relayout();
        SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (!g_top) SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetForegroundWindow(h);
        return 1;
    }
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED || wp == SIZE_MAXIMIZED) {   /* e.g. Win+D / Win+M / Win+Up */
            PostMessageW(h, WM_APP_RESTORE, 0, 0);
            return 0;
        }
        if (!g_inLayout) {   /* user is resizing: derive width + row height, scale text */
            int w = LOWORD(lp), hh = HIWORD(lp);
            g_w96 = MulDiv(w, 96, (int)g_dpi);
            if (g_w96 < 150) g_w96 = 150;
            g_row96 = (MulDiv(hh, 96, (int)g_dpi) - 2 * PAD) / Rows();
            if (g_row96 < 28) g_row96 = 28;
            MakeFonts();
            ApplyShape(w, hh);
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(mem, bmp);
        Paint(mem, rc);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: {
        if (wp == 3 || wp == 4) { if (wp == 4) KillTimer(h, 4); Raise(); return 0; }
        if (wp == 2 && (LONG)(GetTickCount() - g_watchUntil) > 0) KillTimer(h, 2);
        FILETIME ft; IniTime(&ft);
        if (CompareFileTime(&ft, &g_iniTime)) {
            LoadConfig(); Relayout();
            SetWindowPos(h, g_top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (g_dlg) FillList();
        }
        if (wp == 1) { RetryPendingPos(); InvalidateRect(h, NULL, FALSE); Schedule(); }
        return 0;
    }
    case WM_DISPLAYCHANGE:
        RetryPendingPos();
        InvalidateRect(h, NULL, FALSE);
        break;
    case WM_TIMECHANGE:
    case WM_SETTINGCHANGE:
    case WM_POWERBROADCAST:
        InvalidateRect(h, NULL, FALSE); Schedule(); break;
    case WM_LBUTTONDOWN:
        ReleaseCapture();
        SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return 0;
    case WM_EXITSIZEMOVE:
        Relayout();   /* snap height to whole rows, keep on screen */
        SavePos();
        SaveSize();
        return 0;
    case WM_RBUTTONUP: {
        POINT p = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int row = ClockAt(p.x, p.y);
        ClientToScreen(h, &p);
        ShowMenu(h, p.x, p.y, row);
        return 0;
    }
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wp);
        RECT *r = (RECT *)lp;
        g_inLayout = TRUE;
        SetWindowPos(h, NULL, r->left, r->top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        g_inLayout = FALSE;
        Relayout();
        return 0;
    }
    case WM_ENDSESSION: return 0;   /* position is saved whenever it changes; nothing to lose */
    case WM_DESTROY:
        KillTimer(h, 1); KillTimer(h, 2); KillTimer(h, 3); KillTimer(h, 4);
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        if (g_dlg) DestroyWindow(g_dlg);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    HANDLE mtx = CreateMutexW(NULL, FALSE, L"Local\\WorldClockWidget");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        /* Already running: bring that copy back on screen. If it's frozen, replace it. */
        HWND other = NULL;
        for (int i = 0; i < 30 && !(other = FindWindowW(L"WorldClockWidget", NULL)); i++) Sleep(100);
        if (other) {
            DWORD_PTR res = 0;
            if (SendMessageTimeoutW(other, WM_APP_SHOW, 0, 0, SMTO_ABORTIFHUNG, 3000, &res) && res == 1)
                return 0;
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            HANDLE p = pid ? OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid) : NULL;
            if (p) { TerminateProcess(p, 1); WaitForSingleObject(p, 3000); CloseHandle(p); }
        }
        /* no responsive copy left: carry on and start normally */
    }

    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    GetModuleFileNameW(NULL, g_exe, MAX_PATH);
    PickIniPath();
    LoadConfig();

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"WorldClockWidget";
    RegisterClassW(&wc);

    g_inLayout = TRUE;   /* the 10x10 creation size must not be taken as a user resize */
    g_wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_LAYERED | (g_top ? WS_EX_TOPMOST : 0),
                            wc.lpszClassName, L"World Clock", WS_POPUP | WS_THICKFRAME,
                            0, 0, 10, 10, NULL, NULL, inst, NULL);
    g_dpi = GetDpiForWindow(g_wnd);
    if (!g_dpi) g_dpi = 96;
    PlaceInitially();
    g_inLayout = FALSE;
    g_dpi = GetDpiForWindow(g_wnd);   /* may differ if restored onto another monitor */
    if (!g_dpi) g_dpi = 96;
    Relayout();

    ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_wnd);
    Schedule();
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    AddTray();
    UpdateRaiseTimer();
    HWINEVENTHOOK hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, OnForeground,
                                         0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (g_dlg && IsDialogMessageW(g_dlg, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (hook) UnhookWinEvent(hook);
    if (mtx) CloseHandle(mtx);
    return 0;
}
