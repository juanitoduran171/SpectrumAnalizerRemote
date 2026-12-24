#include "Background.h"

#if defined (_WIN32)
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>

void runAtFullSpeedInBackground()
{
    PROCESS_POWER_THROTTLING_STATE s {};
    s.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    s.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    SetProcessInformation (GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof s);
    s.ControlMask = 0x4; // PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION: sólo Windows 11, los demás lo rechazan
    SetProcessInformation (GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof s);
}
#elif ! defined (__APPLE__)
void runAtFullSpeedInBackground() {}
#endif
