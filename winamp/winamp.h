#pragma once
// Lo justo de la API pública de Winamp (dsp.h, out.h, wa_ipc.h). Todo cdecl.
#include <windows.h>

struct winampDSPModule
{
    char* description;
    HWND hwndParent;
    HINSTANCE hDllInstance;
    void (*Config) (winampDSPModule*);
    int  (*Init) (winampDSPModule*);        // 0 = bien
    int  (*ModifySamples) (winampDSPModule*, short* samples, int count, int bits, int channels, int rate);
    void (*Quit) (winampDSPModule*);
    void* userData;
};

struct winampDSPHeader
{
    int version;                            // 0x20: sin los campos nuevos
    char* description;
    winampDSPModule* (*getModule) (int);
};

struct Out_Module
{
    int version;
    char* description;
    intptr_t id;
    HWND hMainWindow;
    HINSTANCE hDllInstance;
    void (*Config) (HWND);
    void (*About) (HWND);
    void (*Init)();
    void (*Quit)();
    int  (*Open) (int rate, int channels, int bits, int bufferMs, int prebufferMs);
    void (*Close)();
    int  (*Write) (char*, int);
    int  (*CanWrite)();
    int  (*IsPlaying)();
    int  (*Pause) (int);
    void (*SetVolume) (int);
    void (*SetPan) (int);
    void (*Flush) (int ms);
    int  (*GetOutputTime)();                // ms que ya sonaron
    int  (*GetWrittenTime)();               // ms entregados a la salida
};

enum { WM_WA_IPC = WM_USER, IPC_GETOUTPUTPLUGIN = 625 };
