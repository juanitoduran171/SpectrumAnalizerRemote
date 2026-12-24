// Hace de Winamp: carga la DLL, entrega el audio 1,5 s antes de que "suene" y
// contesta por el reloj de salida. 1 kHz durante 8 s y después 4 kHz.
#include "../winamp/winamp.h"
#include <cmath>
#include <cstdio>
#include <thread>
#include <atomic>
#include <vector>

static std::atomic<int> written { 0 };
static ULONGLONG start;
static int outputTime() { return start ? (int) (GetTickCount64() - start) : 0; }
static int writtenTime() { return written; }
static Out_Module out {};
static char exeName[] = "C:\\Winamp\\Plugins\\winamp_host.exe";

extern "C" __declspec (dllexport) Out_Module* winampGetOutModule() { return &out; }

static LRESULT CALLBACK proc (HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_WA_IPC && b == IPC_GETOUTPUTPLUGIN)
        return (LRESULT) exeName;
    return DefWindowProcA (w, m, a, b);
}

int main (int, char** v)
{
    out.GetOutputTime = outputTime;
    out.GetWrittenTime = writtenTime;
    WNDCLASSA c {};
    c.lpfnWndProc = proc;
    c.lpszClassName = "FakeWinamp";
    RegisterClassA (&c);
    HWND w = CreateWindowA ("FakeWinamp", "", 0, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);

    HMODULE dll = LoadLibraryA (v[1]);
    if (! dll) { printf ("no carga: %lu\n", GetLastError()); return 2; }
    auto get = (winampDSPHeader* (*) (HWND)) GetProcAddress (dll, "winampDSPGetHeader2");
    if (! get) { puts ("sin winampDSPGetHeader2"); return 3; }
    auto* m = get (w)->getModule (0);
    m->hwndParent = w;
    m->hDllInstance = dll;
    if (m->Init (m) != 0 || get (w)->getModule (1) != nullptr) return 4;
    printf ("%s\n", m->description);

    FILETIME ft;
    GetSystemTimeAsFileTime (&ft);
    start = GetTickCount64();
    printf ("inicio %.3f\n", (double) ((((unsigned long long) ft.dwHighDateTime << 32) | ft.dwLowDateTime) - 116444736000000000ULL) / 1e7);
    fflush (stdout);

    std::atomic<bool> done { false }, damaged { false };
    std::thread decoder ([&]
    {
        std::vector<short> b (576 * 2), copy;
        for (long long n = 0; n < 44100 * 14; n += 576)
        {
            while (writtenTime() - outputTime() > 1500) Sleep (5);
            for (int i = 0; i < 576; ++i)
                b[i * 2] = b[i * 2 + 1] = (short) (16000 * std::sin (2 * 3.14159265358979 * (n + i < 44100 * 8 ? 1000 : 4000) * (n + i) / 44100.));
            copy = b;
            if (m->ModifySamples (m, b.data(), 576, 16, 2, 44100) != 576 || copy != b) damaged = true;
            written = (int) ((n + 576) * 1000 / 44100);
        }
        done = true;
    });

    bool shown = false;
    while (! done)
    {
        MSG msg;
        while (PeekMessageA (&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&msg); DispatchMessageA (&msg); }
        if (! shown && outputTime() > 2000) { m->Config (m); shown = true; }
        Sleep (5);
    }
    decoder.join();
    m->Quit (m);
    m->Init (m);  // apagar y encender el plugin en Preferencias
    m->Quit (m);
    FreeLibrary (dll);
    puts (damaged ? "AUDIO MODIFICADO" : "fin");
    return damaged ? 5 : 0;
}
