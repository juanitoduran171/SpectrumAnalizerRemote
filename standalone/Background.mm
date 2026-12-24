#import <Foundation/Foundation.h>
#include "Background.h"

void runAtFullSpeedInBackground()
{
    // Dura lo que la app. El Mac sí puede dormirse.
    static id activity = [[[NSProcessInfo processInfo]
        beginActivityWithOptions: NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical
                          reason: @"Sending spectrum in real time"] retain];
    (void) activity;
}
