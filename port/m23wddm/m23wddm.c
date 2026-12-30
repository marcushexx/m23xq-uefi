// m23wddm.exe install | start | remove   (administrator). Adds the graphics card to Windows, starts its driver once Windows is up, or takes it away.
#include <windows.h>
#include <setupapi.h>
#include <newdev.h>
#include <cfgmgr32.h>
#define DIR L"C:\\m23wddm\\"
static const GUID Cls = { 0x4d36e968, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const DEVPROPKEY ProbSt = { { 0x4340a6c5, 0x93fa, 0x4706, { 0x97, 0x2c, 0x7b, 0x64, 0x80, 0x08, 0xa5, 0xa7 } }, 12 };      // DEVPKEY_Device_ProblemStatus
static const WCHAR Hwid[] = L"ROOT\\M23WDDM\0";      // with the second zero of a multi-string
void *memset (void *d, int c, size_t n) { volatile char *a = d; while (n--) *a++ = (char)c; return d; }
void *memcpy (void *d, const void *s, size_t n) { volatile char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
static HANDLE Out;
static void Say (const char *f, ULONG a) { char s[300]; DWORD n; wsprintfA (s, f, a); lstrcatA (s, "\r\n"); WriteFile (GetStdHandle (STD_OUTPUT_HANDLE), s, lstrlenA (s), &n, 0); if (Out != INVALID_HANDLE_VALUE) WriteFile (Out, s, lstrlenA (s), &n, 0); }
static BOOL Find (HDEVINFO *l, SP_DEVINFO_DATA *d)
{
    WCHAR id[200]; DWORD i;
    *l = SetupDiGetClassDevsW (&Cls, L"ROOT", 0, 0); if (*l == INVALID_HANDLE_VALUE) return FALSE;
    for (i = 0; d->cbSize = sizeof *d, SetupDiEnumDeviceInfo (*l, i, d); i++)
    {
        memset (id, 0, sizeof id);
        if (SetupDiGetDeviceRegistryPropertyW (*l, d, SPDRP_HARDWAREID, 0, (BYTE *)id, sizeof id - 4, 0) && !lstrcmpiW (id, Hwid)) return TRUE;
    }
    SetupDiDestroyDeviceInfoList (*l); return FALSE;
}
static int State (void)
{
    HDEVINFO l; SP_DEVINFO_DATA d; ULONG s = 0, p = 0, why = 0, n = sizeof why; DEVPROPTYPE ty;
    if (!Find (&l, &d)) { Say ("Karty nie ma w systemie.", 0); return 1; }
    CM_Get_DevNode_Status (&s, &p, d.DevInst, 0); CM_Get_DevNode_PropertyW (d.DevInst, &ProbSt, &ty, (BYTE *)&why, &n, 0); SetupDiDestroyDeviceInfoList (l);
    if (s & DN_STARTED) { Say ("M23_WDDM_KARTA_DZIALA", 0); return 0; }
    Say ("M23_WDDM_KARTA_NIE_DZIALA kod %u", p); Say ("powod %x", why); return 1;
}
static BOOL Go (void)               // the driver refuses to load without this key, which does not survive a restart
{
    HKEY k; LONG e;
    if (GetFileAttributesW (DIR L"proba.txt") != INVALID_FILE_ATTRIBUTES) { Say ("Poprzedni start sterownika nie dobiegl konca, wiec go nie uruchamiam. Skasuj C:\\m23wddm\\proba.txt, zeby sprobowac znowu.", 0); return FALSE; }
    e = RegCreateKeyExW (HKEY_LOCAL_MACHINE, L"SOFTWARE\\M23WddmGo", 0, 0, REG_OPTION_VOLATILE, KEY_READ, 0, &k, 0);
    if (e) { Say ("Brak dostepu do rejestru, blad %u", (ULONG)e); return FALSE; }
    RegCloseKey (k); return TRUE;
}
static int Install (void)
{
    HDEVINFO l; SP_DEVINFO_DATA d; BOOL again = FALSE;
    if (!Go ()) return 1;
    if (!Find (&l, &d))
    {
        l = SetupDiCreateDeviceInfoList (&Cls, 0); d.cbSize = sizeof d;
        if (l == INVALID_HANDLE_VALUE || !SetupDiCreateDeviceInfoW (l, L"M23WDDM", &Cls, 0, 0, DICD_GENERATE_ID, &d) || !SetupDiSetDeviceRegistryPropertyW (l, &d, SPDRP_HARDWAREID, (const BYTE *)Hwid, sizeof Hwid)
            || !SetupDiCallClassInstaller (DIF_REGISTERDEVICE, l, &d)) { Say ("Nie moge dodac karty, blad %x", GetLastError ()); return 1; }
    }
    SetupDiDestroyDeviceInfoList (l);
    if (!UpdateDriverForPlugAndPlayDevicesW (0, Hwid, DIR L"m23wddm.inf", INSTALLFLAG_FORCE, &again)) { Say ("Instalacja sterownika, blad %x", GetLastError ()); return 1; }
    if (again) Say ("Windows prosi o restart.", 0);
    return State ();
}
static int Start (void)
{
    HDEVINFO l; SP_DEVINFO_DATA d; SP_PROPCHANGE_PARAMS p;
    if (!Go ()) return 1;
    if (!Find (&l, &d)) { Say ("Karty nie ma w systemie.", 0); return 1; }
    memset (&p, 0, sizeof p); p.ClassInstallHeader.cbSize = sizeof (SP_CLASSINSTALL_HEADER); p.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE; p.StateChange = DICS_PROPCHANGE; p.Scope = DICS_FLAG_CONFIGSPECIFIC;
    if (!SetupDiSetClassInstallParamsW (l, &d, &p.ClassInstallHeader, sizeof p) || !SetupDiCallClassInstaller (DIF_PROPERTYCHANGE, l, &d)) { Say ("Start karty, blad %x", GetLastError ()); SetupDiDestroyDeviceInfoList (l); return 1; }
    SetupDiDestroyDeviceInfoList (l); return State ();
}
static int Remove (void)
{
    HDEVINFO l; SP_DEVINFO_DATA d; BOOL again = FALSE;
    if (!Find (&l, &d)) { Say ("Karty nie ma w systemie.", 0); return 0; }
    if (!DiUninstallDevice (0, l, &d, 0, &again)) { Say ("Usuwanie, blad %x", GetLastError ()); return 1; }
    SetupDiDestroyDeviceInfoList (l); Say (again ? "Usunieta, potrzebny restart." : "Usunieta.", 0); return 0;
}
void Main (void)
{
    const WCHAR *c = GetCommandLineW (); int n = lstrlenW (c), r = 2; while (n && c[n - 1] == ' ') n--; c += n;
    Out = CreateFileW (DIR L"stan.txt", GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
#define IS(s) (n >= (int)(sizeof s / 2 - 1) && CompareStringOrdinal (c - (sizeof s / 2 - 1), sizeof s / 2 - 1, s, sizeof s / 2 - 1, TRUE) == CSTR_EQUAL)
    if (IS (L" install")) r = Install (); else if (IS (L" start")) r = Start (); else if (IS (L" remove")) r = Remove (); else r = State ();
    CloseHandle (Out); ExitProcess ((UINT)r);
}
