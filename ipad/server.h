// Servidor del iPad (C puro, sin dependencias de Apple). Protocolo en plugin/src/Link.h.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define SPH_PORT 7700

typedef struct {
    void *context;
    // Los dos llegan en el hilo de red.
    void (*message)(void *context, char type, const uint8_t *data, size_t size);
    void (*connection)(void *context, const char *ip); // NULL = desconectado
} SphCallbacks;

int  sph_start(SphCallbacks callbacks); // 0 si todo fue bien
void sph_stop(void);                    // espera a que termine el hilo
void sph_send_command(const char *json, size_t size);
