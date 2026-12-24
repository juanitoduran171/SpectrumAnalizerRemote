#include "Loopback.h"

#if JUCE_WINDOWS
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <initguid.h>
 #include <windows.h>
 #include <audioclient.h>
 #include <ks.h>
 #include <ksmedia.h>
 #include <mmdeviceapi.h>
 #include <wrl/client.h>

using Microsoft::WRL::ComPtr;

bool Loopback::available() { return true; }

static juce::String deviceId (IMMDevice* d)
{
    LPWSTR id = nullptr;
    if (d == nullptr || FAILED (d->GetId (&id)))
        return {};
    const juce::String s (id);
    CoTaskMemFree (id);
    return s;
}

void Loopback::run()
{
    const bool com = SUCCEEDED (CoInitializeEx (nullptr, COINIT_MULTITHREADED));
    while (! threadShouldExit())
    {
        capture(); // vuelve si cambia la salida por defecto o se desconecta
        running = false;
        wait (500);
    }
    if (com)
        CoUninitialize();
}

void Loopback::capture()
{
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> reader;

    if (FAILED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS (&devices)))
        || FAILED (devices->GetDefaultAudioEndpoint (eRender, eConsole, &device))
        || FAILED (device->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) client.GetAddressOf())))
        return;

    WAVEFORMATEX* f = nullptr;
    if (FAILED (client->GetMixFormat (&f)))
        return;
    const auto* ext = f->wFormatTag == WAVE_FORMAT_EXTENSIBLE ? reinterpret_cast<const WAVEFORMATEXTENSIBLE*> (f) : nullptr;
    const bool isFloat = f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || (ext && ext->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
    const bool isPcm   = f->wFormatTag == WAVE_FORMAT_PCM        || (ext && ext->SubFormat == KSDATAFORMAT_SUBTYPE_PCM);
    const int channels = f->nChannels, bits = f->wBitsPerSample;
    const double rate = f->nSamplesPerSec;
    const bool known = channels > 0 && ((isFloat && bits == 32) || (isPcm && (bits == 16 || bits == 32)));
    const auto opened = known ? client->Initialize (AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 1000000, 0, f, nullptr) : E_FAIL;
    CoTaskMemFree (f);
    if (FAILED (opened) || FAILED (client->GetService (IID_PPV_ARGS (&reader))) || FAILED (client->Start()))
        return;

    const auto id = deviceId (device.Get());
    onStart (rate);
    running = true;

    std::vector<float> left, right;
    auto checked = juce::Time::getMillisecondCounter();
    while (! threadShouldExit())
    {
        UINT32 packet = 0;
        HRESULT hr;
        while (SUCCEEDED (hr = reader->GetNextPacketSize (&packet)) && packet > 0)
        {
            BYTE* data = nullptr;
            UINT32 n = 0;
            DWORD flags = 0;
            if (FAILED (hr = reader->GetBuffer (&data, &n, &flags, nullptr, nullptr)))
                break;
            left.assign (n, 0.f);
            right.assign (n, 0.f);
            if (! (flags & AUDCLNT_BUFFERFLAGS_SILENT))
            {
                const int r = channels > 1 ? 1 : 0;
                const auto sample = [&] (size_t i) -> float
                {
                    if (isFloat)    return reinterpret_cast<const float*> (data)[i];
                    if (bits == 16) return (float) reinterpret_cast<const int16_t*> (data)[i] / 32768.f;
                    return (float) reinterpret_cast<const int32_t*> (data)[i] / 2147483648.f;
                };
                for (size_t i = 0; i < n; ++i)
                {
                    left[i]  = sample (i * (size_t) channels);
                    right[i] = sample (i * (size_t) channels + (size_t) r);
                }
            }
            reader->ReleaseBuffer (n);
            onAudio (left.data(), right.data(), (int) n);
        }
        if (FAILED (hr))
            break; // p. ej. AUDCLNT_E_DEVICE_INVALIDATED

        const auto now = juce::Time::getMillisecondCounter();
        if (now - checked > 1000)
        {
            checked = now;
            ComPtr<IMMDevice> current;
            devices->GetDefaultAudioEndpoint (eRender, eConsole, &current);
            if (deviceId (current.Get()) != id)
                break;
        }
        Thread::sleep (4);
    }
    client->Stop();
}

#else
bool Loopback::available() { return false; }
void Loopback::run() {}
void Loopback::capture() {}
#endif
