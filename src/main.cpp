// Tavrynexo Boot - bootable USB creator for Windows 10/11
// Developer: Radwan Al-Masouri (رضوان المسوري)
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <winioctl.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <functional>
#include <cwctype>
#include <cstring>

// ---------------------------------------------------------------- strings
enum {
    S_TITLE, S_SUB, S_DEV, S_DEVICE, S_REFRESH, S_ISO, S_SELECT, S_MODE, S_MODE_ISO, S_MODE_DD,
    S_PART, S_FS, S_LABEL, S_QUICK, S_BYPASS, S_STATUS, S_READY, S_START, S_CLOSE, S_LANG, S_ABOUT,
    S_NODEV, S_NOISO, S_CONFIRM, S_DONE, S_FAIL, S_FILTER, S_ABOUTTXT, S_WARN, S_BUSY,
    S_FMT, S_MOUNT, S_COPY, S_SPLIT, S_BOOT, S_WRITE, S_NOTWIN, S_TOOBIG, S_GPTFAT, S_COUNT
};

static const wchar_t* STR[2][S_COUNT] = {
    { L"Tavrynexo Boot", L"Create bootable USB drives", L"Developer: Radwan Al-Masouri",
      L"Device", L"Refresh", L"Boot selection (ISO / IMG)", L"Select", L"Write mode",
      L"Windows installation (extract files)", L"DD image mode (Linux and others)",
      L"Partition scheme", L"File system", L"Volume label", L"Quick format",
      L"Remove TPM 2.0 / Secure Boot / 4GB RAM requirements", L"Status", L"READY",
      L"START", L"CLOSE", L"العربية", L"About", L"No USB drive found",
      L"Please select an ISO or IMG file first.",
      L"WARNING: ALL DATA on this drive will be DESTROYED:\n\n", L"Completed successfully. You can now eject the drive.",
      L"Failed: ", L"Disk images (*.iso;*.img)\0*.iso;*.img\0All files\0*.*\0",
      L"Tavrynexo Boot 1.0\nBootable USB creator for Windows 10 / 11\n\nDeveloper: Radwan Al-Masouri",
      L"\n\nContinue?", L"An operation is running. Please wait.",
      L"Preparing the drive...", L"Mounting the image...", L"Copying files...", L"Splitting install.wim for FAT32...",
      L"Writing boot sector...", L"Writing image to the drive...",
      L"Warning: this ISO is not a Windows installer. Use DD image mode for Linux images.",
      L"The image is larger than the selected drive.", L"GPT selected: FAT32 is used for UEFI compatibility." },
    { L"Tavrynexo Boot", L"إنشاء أقراص USB قابلة للإقلاع", L"المطوّر: رضوان المسوري",
      L"الجهاز", L"تحديث", L"اختيار ملف الإقلاع (ISO / IMG)", L"اختيار", L"وضع الكتابة",
      L"تنصيب Windows (استخراج الملفات)", L"وضع DD (لينكس وغيره)",
      L"مخطط التقسيم", L"نظام الملفات", L"تسمية وحدة التخزين", L"تهيئة سريعة",
      L"إزالة متطلبات TPM 2.0 و Secure Boot و 4GB RAM", L"الحالة", L"جاهز",
      L"ابدأ", L"إغلاق", L"English", L"حول", L"لم يتم العثور على قرص USB",
      L"يرجى اختيار ملف ISO أو IMG أولاً.",
      L"تحذير: سيتم حذف جميع البيانات على هذا القرص:\n\n", L"اكتملت العملية بنجاح. يمكنك الآن إخراج القرص.",
      L"فشلت العملية: ", L"ملفات الأقراص (*.iso;*.img)\0*.iso;*.img\0كل الملفات\0*.*\0",
      L"Tavrynexo Boot 1.0\nأداة إنشاء أقراص USB قابلة للإقلاع لنظام Windows 10 / 11\n\nالمطوّر: رضوان المسوري",
      L"\n\nهل تريد المتابعة؟", L"هناك عملية قيد التنفيذ. يرجى الانتظار.",
      L"جارٍ تجهيز القرص...", L"جارٍ تحميل الصورة...", L"جارٍ نسخ الملفات...", L"جارٍ تقسيم install.wim لنظام FAT32...",
      L"جارٍ كتابة قطاع الإقلاع...", L"جارٍ كتابة الصورة على القرص...",
      L"تنبيه: هذا الملف ليس مثبّت Windows. استخدم وضع DD لصور لينكس.",
      L"حجم الصورة أكبر من سعة القرص المحدد.", L"تم اختيار GPT: سيتم استخدام FAT32 لتوافق UEFI." }
};

static int g_lang = 0;
static const wchar_t* T(int id) { return STR[g_lang][id]; }

// ---------------------------------------------------------------- ids
enum {
    IDC_DEV = 101, IDC_REFRESH, IDC_ISO, IDC_BROWSE, IDC_MODE, IDC_PART, IDC_FS, IDC_LABEL,
    IDC_QUICK, IDC_BYPASS, IDC_PROG, IDC_STATUS, IDC_START, IDC_CLOSE, IDC_LANG, IDC_ABOUT,
    IDC_L1 = 201, IDC_L2, IDC_L3, IDC_L4, IDC_L5, IDC_L6, IDC_L7
};
#define WM_T_PROG   (WM_APP + 1)
#define WM_T_STATUS (WM_APP + 2)
#define WM_T_DONE   (WM_APP + 3)

struct Dev { int idx; ULONGLONG size; std::wstring name; };
struct Job {
    int disk; ULONGLONG size; std::wstring iso; int mode; int part; int fs;
    std::wstring label; bool quick; bool bypass;
};

static HINSTANCE g_inst;
static HWND g_wnd;
static HFONT g_font = nullptr;
static int g_dpi = 96;
static std::vector<Dev> g_devs;
static std::atomic<bool> g_busy(false);
static HICON g_icon = nullptr;

static int D(int v) { return MulDiv(v, g_dpi, 96); }
static HWND C(int id) { return GetDlgItem(g_wnd, id); }

// ---------------------------------------------------------------- helpers
static void Post(const std::wstring& s) { PostMessageW(g_wnd, WM_T_STATUS, 0, (LPARAM)new std::wstring(s)); }
static void Prog(int p) { PostMessageW(g_wnd, WM_T_PROG, p, 0); }

static std::wstring SizeStr(ULONGLONG b) {
    double g = b / 1073741824.0;
    wchar_t buf[64];
    if (g >= 1) swprintf(buf, 64, L"%.1f GB", g);
    else swprintf(buf, 64, L"%.0f MB", b / 1048576.0);
    return buf;
}

static std::wstring Narrow2W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_OEMCP, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_OEMCP, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

// Runs a process hidden. If poll is given, output is discarded and poll() is called every 500 ms.
static DWORD RunProcess(const std::wstring& cmd, std::wstring* out = nullptr,
                        std::function<void()> poll = nullptr) {
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE rd = nullptr, wr = nullptr;
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, nullptr);
    bool capture = (poll == nullptr);
    if (capture) {
        if (!CreatePipe(&rd, &wr, &sa, 0)) { if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul); return (DWORD)-1; }
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    }
    STARTUPINFOW si{}; si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    si.hStdInput = nul;
    si.hStdOutput = capture ? wr : nul;
    si.hStdError = capture ? wr : nul;
    PROCESS_INFORMATION pi{};
    std::wstring c = cmd;
    BOOL ok = CreateProcessW(nullptr, &c[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (wr) CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!ok) { if (rd) CloseHandle(rd); return (DWORD)-1; }
    std::string buf;
    if (capture) {
        char tmp[4096]; DWORD n;
        while (ReadFile(rd, tmp, sizeof(tmp), &n, nullptr) && n) buf.append(tmp, n);
        CloseHandle(rd);
    } else {
        while (WaitForSingleObject(pi.hProcess, 500) == WAIT_TIMEOUT) poll();
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD ec = 1; GetExitCodeProcess(pi.hProcess, &ec);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    if (out) *out = Narrow2W(buf);
    return ec;
}

static bool Diskpart(const std::string& script, std::wstring& out) {
    wchar_t dir[MAX_PATH], file[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    GetTempFileNameW(dir, L"tbx", 0, file);
    HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w; WriteFile(h, script.data(), (DWORD)script.size(), &w, nullptr); CloseHandle(h);
    DWORD ec = RunProcess(L"diskpart.exe /s \"" + std::wstring(file) + L"\"", &out);
    DeleteFileW(file);
    return ec == 0;
}

static std::string SafeLabel(const std::wstring& l, size_t maxLen) {
    std::string r;
    for (wchar_t ch : l) {
        if (r.size() >= maxLen) break;
        if ((ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') || ch == L'_' || ch == L'-' || ch == L' ')
            r.push_back((char)ch);
    }
    if (r.empty()) r = "TAVRYNEXO";
    return r;
}

static wchar_t FreeLetter() {
    DWORD m = GetLogicalDrives();
    for (wchar_t c = L'Z'; c >= L'D'; --c) if (!(m & (1u << (c - L'A')))) return c;
    return 0;
}

// ---------------------------------------------------------------- devices
static std::vector<Dev> EnumUsb() {
    std::vector<Dev> v;
    for (int i = 0; i < 32; ++i) {
        std::wstring p = L"\\\\.\\PhysicalDrive" + std::to_wstring(i);
        HANDLE h = CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        STORAGE_PROPERTY_QUERY q{}; q.PropertyId = StorageDeviceProperty; q.QueryType = PropertyStandardQuery;
        alignas(8) BYTE buf[1024]; DWORD br = 0;
        bool usb = false; std::wstring name;
        if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), buf, sizeof(buf), &br, nullptr)) {
            auto* d = (STORAGE_DEVICE_DESCRIPTOR*)buf;
            if (d->BusType == BusTypeUsb) {
                usb = true;
                std::string s;
                if (d->VendorIdOffset) s += (char*)buf + d->VendorIdOffset;
                while (!s.empty() && s.back() == ' ') s.pop_back();
                if (d->ProductIdOffset) { if (!s.empty()) s += ' '; s += (char*)buf + d->ProductIdOffset; }
                while (!s.empty() && s.back() == ' ') s.pop_back();
                name = Narrow2W(s);
                if (name.empty()) name = L"USB Drive";
            }
        }
        GET_LENGTH_INFORMATION gl{};
        if (usb && DeviceIoControl(h, IOCTL_DISK_GET_LENGTH_INFO, nullptr, 0, &gl, sizeof(gl), &br, nullptr) && gl.Length.QuadPart > 0) {
            Dev d; d.idx = i; d.size = (ULONGLONG)gl.Length.QuadPart;
            d.name = name + L" (Disk " + std::to_wstring(i) + L") [" + SizeStr(d.size) + L"]";
            v.push_back(d);
        }
        CloseHandle(h);
    }
    return v;
}

static void RefreshDevices() {
    g_devs = EnumUsb();
    HWND cb = C(IDC_DEV);
    SendMessageW(cb, CB_RESETCONTENT, 0, 0);
    if (g_devs.empty()) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)T(S_NODEV));
    for (auto& d : g_devs) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)d.name.c_str());
    SendMessageW(cb, CB_SETCURSEL, 0, 0);
}

// ---------------------------------------------------------------- work
static bool WriteDD(const Job& j, std::wstring& err) {
    HANDLE hi = CreateFileW(j.iso.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hi == INVALID_HANDLE_VALUE) { err = L"Cannot open image file."; return false; }
    LARGE_INTEGER sz{}; GetFileSizeEx(hi, &sz);
    if ((ULONGLONG)sz.QuadPart > j.size) { CloseHandle(hi); err = T(S_TOOBIG); return false; }
    std::wstring p = L"\\\\.\\PhysicalDrive" + std::to_wstring(j.disk);
    HANDLE hd = CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_WRITE_THROUGH, nullptr);
    if (hd == INVALID_HANDLE_VALUE) { CloseHandle(hi); err = L"Cannot open the drive for writing (error " + std::to_wstring(GetLastError()) + L")."; return false; }
    DWORD br; DeviceIoControl(hd, FSCTL_ALLOW_EXTENDED_DASD_IO, nullptr, 0, nullptr, 0, &br, nullptr);
    const DWORD CH = 1 << 20;
    BYTE* buf = (BYTE*)VirtualAlloc(nullptr, CH, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    ULONGLONG done = 0; bool ok = true;
    while (true) {
        DWORD n = 0;
        if (!ReadFile(hi, buf, CH, &n, nullptr)) { err = L"Read error."; ok = false; break; }
        if (n == 0) break;
        DWORD wn = (n + 4095) & ~4095u;
        if (wn > n) ZeroMemory(buf + n, wn - n);
        DWORD w = 0;
        if (!WriteFile(hd, buf, wn, &w, nullptr) || w != wn) { err = L"Write error (" + std::to_wstring(GetLastError()) + L")."; ok = false; break; }
        done += n;
        Prog((int)(done * 100 / (ULONGLONG)(sz.QuadPart ? sz.QuadPart : 1)));
    }
    if (ok) FlushFileBuffers(hd);
    VirtualFree(buf, 0, MEM_RELEASE); CloseHandle(hd); CloseHandle(hi);
    if (ok) {
        HANDLE hu = CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hu != INVALID_HANDLE_VALUE) { DeviceIoControl(hu, IOCTL_DISK_UPDATE_PROPERTIES, nullptr, 0, nullptr, 0, &br, nullptr); CloseHandle(hu); }
    }
    return ok;
}

static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

static bool ExtractIso(Job j, std::wstring& err) {
    const bool gpt = (j.part == 1);
    if (gpt && j.fs != 0) { j.fs = 0; Post(T(S_GPTFAT)); }
    const bool fat = (j.fs == 0);
    wchar_t drv = FreeLetter();
    if (!drv) { err = L"No free drive letter."; return false; }

    // 1) partition + format
    Post(T(S_FMT)); Prog(2);
    std::string s = "select disk " + std::to_string(j.disk) + "\r\nclean\r\n";
    s += gpt ? "convert gpt\r\n" : "convert mbr\r\n";
    if (fat && j.size > (33ull << 30)) s += "create partition primary size=32000\r\n";
    else s += "create partition primary\r\n";
    if (!gpt) s += "active\r\n";
    s += std::string("format fs=") + (fat ? "fat32" : "ntfs") + (j.quick ? " quick" : "") +
         " label=\"" + SafeLabel(j.label, fat ? 11 : 32) + "\"\r\n";
    s += std::string("assign letter=") + (char)drv + "\r\nexit\r\n";
    std::wstring out;
    if (!Diskpart(s, out)) { err = L"diskpart failed.\n" + out; return false; }
    Sleep(2000);
    std::wstring dst = std::wstring(1, drv) + L":\\";
    Prog(20);

    // 2) mount iso
    Post(T(S_MOUNT));
    std::wstring ip = j.iso; for (size_t i = 0; (i = ip.find(L'\'', i)) != std::wstring::npos; i += 2) ip.insert(i, 1, L'\'');
    std::wstring mountOut;
    RunProcess(L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"(Mount-DiskImage -ImagePath '" + ip +
               L"' -PassThru | Get-Volume).DriveLetter\"", &mountOut);
    wchar_t sl = 0;
    for (wchar_t ch : mountOut) if (iswalpha(ch)) { sl = (wchar_t)towupper(ch); break; }
    auto dismount = [&]() {
        RunProcess(L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"Dismount-DiskImage -ImagePath '" + ip + L"'\"");
    };
    if (!sl) { err = L"Could not mount the ISO."; return false; }
    std::wstring src = std::wstring(1, sl) + L":\\";
    bool win = Exists(src + L"sources\\install.wim") || Exists(src + L"sources\\install.esd") || Exists(src + L"sources\\boot.wim");
    if (!win) Post(T(S_NOTWIN));
    Prog(25);

    // 3) copy
    Post(T(S_COPY));
    HANDLE hf = CreateFileW(j.iso.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    LARGE_INTEGER isz{}; if (hf != INVALID_HANDLE_VALUE) { GetFileSizeEx(hf, &isz); CloseHandle(hf); }
    ULONGLONG total = isz.QuadPart ? (ULONGLONG)isz.QuadPart : 1;
    std::wstring rc = L"robocopy.exe \"" + src + L".\" \"" + dst + L".\" /E /R:1 /W:1 /NFL /NDL /NJH /NJS /NP";
    bool splitWim = fat && Exists(src + L"sources\\install.wim");
    if (splitWim) rc += L" /XF install.wim";
    DWORD ec = RunProcess(rc, nullptr, [&]() {
        ULARGE_INTEGER av{}, tot{}, fr{};
        if (GetDiskFreeSpaceExW(dst.c_str(), &av, &tot, &fr)) {
            ULONGLONG used = tot.QuadPart - fr.QuadPart;
            int p = 25 + (int)(60ull * (used > total ? total : used) / total);
            Prog(p);
        }
    });
    if (ec >= 8) { err = L"File copy failed (robocopy code " + std::to_wstring(ec) + L")."; dismount(); return false; }
    Prog(85);

    // 4) split wim
    if (splitWim) {
        Post(T(S_SPLIT));
        std::wstring dc = L"dism.exe /Split-Image /ImageFile:\"" + src + L"sources\\install.wim\" /SWMFile:\"" + dst +
                          L"sources\\install.swm\" /FileSize:3800";
        DWORD e2 = RunProcess(dc, &out);
        if (e2 != 0) { err = L"DISM split failed.\n" + out; dismount(); return false; }
    }
    Prog(92);

    // 5) bypass
    if (j.bypass && win) {
        const char* xml =
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
            "<unattend xmlns=\"urn:schemas-microsoft-com:unattend\" xmlns:wcm=\"http://schemas.microsoft.com/WMIConfig/2002/State\">\r\n"
            "<settings pass=\"windowsPE\"><component name=\"Microsoft-Windows-Setup\" processorArchitecture=\"amd64\" "
            "publicKeyToken=\"31bf3856ad364e35\" language=\"neutral\" versionScope=\"nonSxS\"><RunSynchronous>\r\n"
            "<RunSynchronousCommand wcm:action=\"add\"><Order>1</Order><Path>reg add HKLM\\SYSTEM\\Setup\\LabConfig /v BypassTPMCheck /t REG_DWORD /d 1 /f</Path></RunSynchronousCommand>\r\n"
            "<RunSynchronousCommand wcm:action=\"add\"><Order>2</Order><Path>reg add HKLM\\SYSTEM\\Setup\\LabConfig /v BypassSecureBootCheck /t REG_DWORD /d 1 /f</Path></RunSynchronousCommand>\r\n"
            "<RunSynchronousCommand wcm:action=\"add\"><Order>3</Order><Path>reg add HKLM\\SYSTEM\\Setup\\LabConfig /v BypassRAMCheck /t REG_DWORD /d 1 /f</Path></RunSynchronousCommand>\r\n"
            "</RunSynchronous></component></settings></unattend>\r\n";
        HANDLE h = CreateFileW((dst + L"autounattend.xml").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, xml, (DWORD)strlen(xml), &w, nullptr); CloseHandle(h); }
    }

    // 6) boot sector (BIOS)
    if (!gpt && win && Exists(src + L"boot\\bootsect.exe")) {
        Post(T(S_BOOT));
        RunProcess(L"\"" + src + L"boot\\bootsect.exe\" /nt60 " + std::wstring(1, drv) + L": /force /mbr", &out);
    }
    Prog(98);
    dismount();
    Prog(100);
    return true;
}

static void Worker(Job j) {
    std::wstring err; bool ok;
    if (j.mode == 1) {
        Post(T(S_FMT)); Prog(0);
        std::wstring out;
        Diskpart("select disk " + std::to_string(j.disk) + "\r\nclean\r\nexit\r\n", out);
        Post(T(S_WRITE));
        ok = WriteDD(j, err);
    } else {
        ok = ExtractIso(j, err);
    }
    PostMessageW(g_wnd, WM_T_DONE, ok ? 1 : 0, (LPARAM)new std::wstring(err));
}

// ---------------------------------------------------------------- UI
static void Place(int id, int x, int y, int w, int h) { MoveWindow(C(id), D(x), D(y), D(w), D(h), TRUE); }

static void DoLayout() {
    const int M = 24, W = 532, HALF = 256, X2 = M + HALF + 20;
    Place(IDC_L1, M, 98, W, 18);   Place(IDC_DEV, M, 118, 428, 220); Place(IDC_REFRESH, M + 438, 117, 94, 28);
    Place(IDC_L2, M, 156, W, 18);  Place(IDC_ISO, M, 176, 428, 26);  Place(IDC_BROWSE, M + 438, 175, 94, 28);
    Place(IDC_L3, M, 214, W, 18);  Place(IDC_MODE, M, 234, W, 220);
    Place(IDC_L4, M, 272, HALF, 18); Place(IDC_PART, M, 292, HALF, 220);
    Place(IDC_L5, X2, 272, HALF, 18); Place(IDC_FS, X2, 292, HALF, 220);
    Place(IDC_L6, M, 330, W, 18);  Place(IDC_LABEL, M, 350, W, 26);
    Place(IDC_QUICK, M, 390, W, 22); Place(IDC_BYPASS, M, 418, W, 22);
    Place(IDC_L7, M, 454, W, 18);  Place(IDC_PROG, M, 476, W, 24); Place(IDC_STATUS, M, 508, W, 44);
    Place(IDC_LANG, M, 568, 96, 36); Place(IDC_ABOUT, M + 106, 568, 80, 36);
    Place(IDC_START, M + 236, 568, 150, 36); Place(IDC_CLOSE, M + 396, 568, 136, 36);
}

static void ApplyText() {
    SetWindowTextW(g_wnd, T(S_TITLE));
    SetWindowTextW(C(IDC_L1), T(S_DEVICE));   SetWindowTextW(C(IDC_REFRESH), T(S_REFRESH));
    SetWindowTextW(C(IDC_L2), T(S_ISO));      SetWindowTextW(C(IDC_BROWSE), T(S_SELECT));
    SetWindowTextW(C(IDC_L3), T(S_MODE));     SetWindowTextW(C(IDC_L4), T(S_PART));
    SetWindowTextW(C(IDC_L5), T(S_FS));       SetWindowTextW(C(IDC_L6), T(S_LABEL));
    SetWindowTextW(C(IDC_QUICK), T(S_QUICK)); SetWindowTextW(C(IDC_BYPASS), T(S_BYPASS));
    SetWindowTextW(C(IDC_L7), T(S_STATUS));   SetWindowTextW(C(IDC_START), T(S_START));
    SetWindowTextW(C(IDC_CLOSE), T(S_CLOSE)); SetWindowTextW(C(IDC_LANG), T(S_LANG));
    SetWindowTextW(C(IDC_ABOUT), T(S_ABOUT));
    if (!g_busy) SetWindowTextW(C(IDC_STATUS), T(S_READY));
    int sel = (int)SendMessageW(C(IDC_MODE), CB_GETCURSEL, 0, 0); if (sel < 0) sel = 0;
    SendMessageW(C(IDC_MODE), CB_RESETCONTENT, 0, 0);
    SendMessageW(C(IDC_MODE), CB_ADDSTRING, 0, (LPARAM)T(S_MODE_ISO));
    SendMessageW(C(IDC_MODE), CB_ADDSTRING, 0, (LPARAM)T(S_MODE_DD));
    SendMessageW(C(IDC_MODE), CB_SETCURSEL, sel, 0);
    int d = (int)SendMessageW(C(IDC_DEV), CB_GETCURSEL, 0, 0);
    if (g_devs.empty()) { SendMessageW(C(IDC_DEV), CB_RESETCONTENT, 0, 0); SendMessageW(C(IDC_DEV), CB_ADDSTRING, 0, (LPARAM)T(S_NODEV)); SendMessageW(C(IDC_DEV), CB_SETCURSEL, 0, 0); }
    (void)d;
    InvalidateRect(g_wnd, nullptr, TRUE);
}

static void ApplyRtl() {
    bool rtl = (g_lang == 1);
    auto set = [](HWND h, bool r) {
        LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
        if (r) ex |= WS_EX_LAYOUTRTL; else ex &= ~(LONG_PTR)WS_EX_LAYOUTRTL;
        SetWindowLongPtrW(h, GWL_EXSTYLE, ex);
    };
    set(g_wnd, rtl);
    EnumChildWindows(g_wnd, [](HWND c, LPARAM l) -> BOOL {
        LONG_PTR ex = GetWindowLongPtrW(c, GWL_EXSTYLE);
        if (l) ex |= WS_EX_LAYOUTRTL; else ex &= ~(LONG_PTR)WS_EX_LAYOUTRTL;
        SetWindowLongPtrW(c, GWL_EXSTYLE, ex);
        return TRUE;
    }, rtl ? 1 : 0);
    DoLayout();
    RedrawWindow(g_wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

static void ApplyFont() {
    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    EnumChildWindows(g_wnd, [](HWND c, LPARAM) -> BOOL { SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE); return TRUE; }, 0);
}

static void Child(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD ex = 0) {
    CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, g_wnd, (HMENU)(INT_PTR)id, g_inst, nullptr);
}

static void SetBusy(bool b) {
    g_busy = b;
    for (int id : { IDC_DEV, IDC_REFRESH, IDC_BROWSE, IDC_MODE, IDC_PART, IDC_FS, IDC_LABEL, IDC_QUICK, IDC_BYPASS, IDC_START, IDC_LANG })
        EnableWindow(C(id), !b);
}

static void OnCreate() {
    Child(L"STATIC", L"", 0, IDC_L1);  Child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_DEV);
    Child(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IDC_REFRESH);
    Child(L"STATIC", L"", 0, IDC_L2);  Child(L"EDIT", L"", ES_READONLY | ES_AUTOHSCROLL, IDC_ISO, WS_EX_CLIENTEDGE);
    Child(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IDC_BROWSE);
    Child(L"STATIC", L"", 0, IDC_L3);  Child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_MODE);
    Child(L"STATIC", L"", 0, IDC_L4);  Child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_PART);
    Child(L"STATIC", L"", 0, IDC_L5);  Child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, IDC_FS);
    Child(L"STATIC", L"", 0, IDC_L6);  Child(L"EDIT", L"TAVRYNEXO", ES_AUTOHSCROLL | WS_TABSTOP, IDC_LABEL, WS_EX_CLIENTEDGE);
    Child(L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_QUICK);
    Child(L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_BYPASS);
    Child(L"STATIC", L"", 0, IDC_L7);
    Child(PROGRESS_CLASSW, L"", PBS_SMOOTH, IDC_PROG);
    Child(L"STATIC", L"", 0, IDC_STATUS);
    Child(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IDC_LANG);
    Child(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IDC_ABOUT);
    Child(L"BUTTON", L"", BS_DEFPUSHBUTTON | WS_TABSTOP, IDC_START);
    Child(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IDC_CLOSE);
    SendMessageW(C(IDC_PART), CB_ADDSTRING, 0, (LPARAM)L"MBR (BIOS + UEFI)");
    SendMessageW(C(IDC_PART), CB_ADDSTRING, 0, (LPARAM)L"GPT (UEFI)");
    SendMessageW(C(IDC_PART), CB_SETCURSEL, 0, 0);
    SendMessageW(C(IDC_FS), CB_ADDSTRING, 0, (LPARAM)L"FAT32");
    SendMessageW(C(IDC_FS), CB_ADDSTRING, 0, (LPARAM)L"NTFS");
    SendMessageW(C(IDC_FS), CB_SETCURSEL, 0, 0);
    SendMessageW(C(IDC_QUICK), BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(C(IDC_PROG), PBM_SETRANGE32, 0, 100);
    ApplyFont(); ApplyText(); RefreshDevices(); DoLayout(); ApplyRtl();
}

static void OnStart() {
    if (g_busy) return;
    int ds = (int)SendMessageW(C(IDC_DEV), CB_GETCURSEL, 0, 0);
    if (g_devs.empty() || ds < 0 || ds >= (int)g_devs.size()) { MessageBoxW(g_wnd, T(S_NODEV), T(S_TITLE), MB_ICONWARNING); return; }
    wchar_t buf[1024]; GetWindowTextW(C(IDC_ISO), buf, 1024);
    if (!buf[0]) { MessageBoxW(g_wnd, T(S_NOISO), T(S_TITLE), MB_ICONWARNING); return; }
    Job j;
    j.disk = g_devs[ds].idx; j.size = g_devs[ds].size; j.iso = buf;
    j.mode = (int)SendMessageW(C(IDC_MODE), CB_GETCURSEL, 0, 0);
    j.part = (int)SendMessageW(C(IDC_PART), CB_GETCURSEL, 0, 0);
    j.fs = (int)SendMessageW(C(IDC_FS), CB_GETCURSEL, 0, 0);
    GetWindowTextW(C(IDC_LABEL), buf, 1024); j.label = buf;
    j.quick = SendMessageW(C(IDC_QUICK), BM_GETCHECK, 0, 0) == BST_CHECKED;
    j.bypass = SendMessageW(C(IDC_BYPASS), BM_GETCHECK, 0, 0) == BST_CHECKED;
    std::wstring msg = std::wstring(T(S_CONFIRM)) + g_devs[ds].name + T(S_WARN);
    if (MessageBoxW(g_wnd, msg.c_str(), T(S_TITLE), MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2 | (g_lang ? MB_RTLREADING | MB_RIGHT : 0)) != IDYES) return;
    SetBusy(true);
    SendMessageW(C(IDC_PROG), PBM_SETPOS, 0, 0);
    std::thread(Worker, j).detach();
}

static void OnBrowse() {
    wchar_t f[MAX_PATH] = L"";
    OPENFILENAMEW o{}; o.lStructSize = sizeof(o); o.hwndOwner = g_wnd; o.lpstrFile = f; o.nMaxFile = MAX_PATH;
    o.lpstrFilter = T(S_FILTER); o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    if (GetOpenFileNameW(&o)) SetWindowTextW(C(IDC_ISO), f);
}

static void Paint(HWND h) {
    PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    RECT hd = rc; hd.bottom = D(84);
    HBRUSH b1 = CreateSolidBrush(RGB(11, 31, 51)); FillRect(dc, &hd, b1); DeleteObject(b1);
    RECT ac = hd; ac.top = ac.bottom - D(4);
    HBRUSH b2 = CreateSolidBrush(RGB(25, 181, 165)); FillRect(dc, &ac, b2); DeleteObject(b2);
    SetBkMode(dc, TRANSPARENT);
    bool rtl = (g_lang == 1);
    int pad = D(24), iconSz = D(48), tx = pad;
    if (g_icon) { DrawIconEx(dc, rtl ? (rc.right - pad - iconSz) : pad, D(14), g_icon, iconSz, iconSz, 0, nullptr, DI_NORMAL); }
    int textOff = g_icon ? iconSz + D(14) : 0;
    HFONT f1 = CreateFontW(-MulDiv(18, g_dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HFONT f2 = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    UINT fl = DT_SINGLELINE | DT_NOPREFIX | (rtl ? (DT_RIGHT | DT_RTLREADING) : DT_LEFT);
    RECT r1 = { tx + (rtl ? 0 : textOff), D(12), rc.right - pad - (rtl ? textOff : 0), D(44) };
    RECT r2 = { r1.left, D(44), r1.right, D(62) };
    RECT r3 = { r1.left, D(62), r1.right, D(80) };
    HGDIOBJ old = SelectObject(dc, f1); SetTextColor(dc, RGB(255, 255, 255)); DrawTextW(dc, T(S_TITLE), -1, &r1, fl);
    SelectObject(dc, f2); SetTextColor(dc, RGB(150, 215, 208)); DrawTextW(dc, T(S_SUB), -1, &r2, fl);
    SetTextColor(dc, RGB(190, 200, 210)); DrawTextW(dc, T(S_DEV), -1, &r3, fl);
    SelectObject(dc, old); DeleteObject(f1); DeleteObject(f2);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: g_wnd = h; g_dpi = GetDpiForWindow(h); OnCreate(); return 0;
    case WM_PAINT: Paint(h); return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w; SetBkColor(dc, GetSysColor(COLOR_WINDOW)); SetBkMode(dc, OPAQUE);
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, GetSysColorBrush(COLOR_WINDOW)); return 1; }
    case WM_DPICHANGED: {
        g_dpi = HIWORD(w); RECT* r = (RECT*)l;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        ApplyFont(); DoLayout(); InvalidateRect(h, nullptr, TRUE); return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_START: OnStart(); break;
        case IDC_CLOSE: SendMessageW(h, WM_CLOSE, 0, 0); break;
        case IDC_BROWSE: OnBrowse(); break;
        case IDC_REFRESH: RefreshDevices(); break;
        case IDC_ABOUT: MessageBoxW(h, T(S_ABOUTTXT), T(S_TITLE), MB_ICONINFORMATION | (g_lang ? MB_RTLREADING | MB_RIGHT : 0)); break;
        case IDC_LANG: g_lang = 1 - g_lang; ApplyText(); ApplyRtl(); break;
        }
        return 0;
    case WM_T_PROG: SendMessageW(C(IDC_PROG), PBM_SETPOS, w, 0); return 0;
    case WM_T_STATUS: { auto* s = (std::wstring*)l; SetWindowTextW(C(IDC_STATUS), s->c_str()); delete s; return 0; }
    case WM_T_DONE: {
        auto* e = (std::wstring*)l; bool ok = w != 0;
        SetBusy(false);
        if (ok) { SendMessageW(C(IDC_PROG), PBM_SETPOS, 100, 0); SetWindowTextW(C(IDC_STATUS), T(S_DONE)); MessageBoxW(h, T(S_DONE), T(S_TITLE), MB_ICONINFORMATION | (g_lang ? MB_RTLREADING | MB_RIGHT : 0)); }
        else { std::wstring t = std::wstring(T(S_FAIL)) + *e; SetWindowTextW(C(IDC_STATUS), t.c_str()); MessageBoxW(h, t.c_str(), T(S_TITLE), MB_ICONERROR | (g_lang ? MB_RTLREADING | MB_RIGHT : 0)); }
        delete e; RefreshDevices(); return 0;
    }
    case WM_DEVICECHANGE: if (!g_busy && (w == 0x8000 || w == 0x8004)) RefreshDevices(); return 0;
    case WM_CLOSE:
        if (g_busy) { MessageBoxW(h, T(S_BUSY), T(S_TITLE), MB_ICONINFORMATION); return 0; }
        DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    g_inst = hi;
    if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ARABIC) g_lang = 1;
    INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&ic);
    g_icon = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, 256, 256, LR_DEFAULTCOLOR);
    HICON small = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW); wc.lpszClassName = L"TavrynexoBootWnd";
    wc.hIcon = g_icon; wc.hIconSm = small ? small : g_icon;
    RegisterClassExW(&wc);
    UINT dpi = GetDpiForSystem();
    RECT r = { 0, 0, MulDiv(580, dpi, 96), MulDiv(628, dpi, 96) };
    DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectExForDpi(&r, st, FALSE, 0, dpi);
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"Tavrynexo Boot", st, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, nullptr, nullptr, hi, nullptr);
    if (!h) return 1;
    ShowWindow(h, show); UpdateWindow(h);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(h, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    return (int)msg.wParam;
}
