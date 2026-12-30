// El motor del plugin corriendo en el propio dispositivo, para el micrófono.
#pragma once
#include "scene.h"

#ifdef __cplusplus
extern "C" {
#endif

const char *sph_local_tables(void);  // JSON: lo de 'H' más defaults, presetValues, colorDefaults y factorySchemes

// configure, reset y tick, desde un solo hilo; feed puede ir en el de audio.
void sph_local_configure(double rate, int choice, SphState *out); // choice: valor de bandsPerOctave. Pone bands y freqMin/Max
void sph_local_reset(void);
void sph_local_feed(const int16_t *mono, int samples, float gain);
void sph_local_tick(const int *values, SphFrame *out);            // cada 16 ms

#ifdef __cplusplus
}
#endif
