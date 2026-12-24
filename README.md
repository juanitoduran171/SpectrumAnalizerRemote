# Seven Phases Remote

Port del [Seven Phases Spectrum Analyzer](https://github.com/netphoria/spectrum-analyzer)
(Max Mikhailov, MIT) partido en dos:

- **Plugin VST3** (Windows, 64 bits): analiza el audio de la pista. No lo modifica.
- **App nativa para iPad** (iOS 9, armv7, con jailbreak): dibuja el espectro y tiene todos los ajustes.

El motor es el banco de filtros original, no una FFT. `tests/compare.sh` lo compara con el código original.

## Instalar

1. **PC:** copia la carpeta `Seven Phases Remote.vst3` a `C:\Program Files\Common Files\VST3` y vuelve a escanear plugins en el DAW.
2. **iPad:** copia el `.deb` e instálalo (cambia `IP_DEL_IPAD`):

   ```
   scp -O -oHostKeyAlgorithms=+ssh-rsa com.estudio.sevenphases_0.1.0_iphoneos-arm.deb root@IP_DEL_IPAD:/var/root/
   ```

   ```
   ssh -oHostKeyAlgorithms=+ssh-rsa root@IP_DEL_IPAD "dpkg -i /var/root/com.estudio.sevenphases_0.1.0_iphoneos-arm.deb"
   ```

3. Abre la app y carga el plugin en una pista. Con los dos en la misma red se encuentran solos. Si no, escribe la IP que muestra el iPad en la ventana del plugin.

## Usar el iPad

| Gesto | Acción |
|---|---|
| Un toque | Barra con Ajustes, Congelar y Reiniciar |
| Doble toque | Reiniciar picos y medias |
| Mantener y arrastrar | Leer frecuencia y nivel |

Los ajustes se guardan con el proyecto del DAW y se pueden automatizar. Con varias pistas, el iPad muestra la primera que se conecta; las demás esperan.

## Diferencias con el original

- No está *Use presets to manage display size*: el iPad siempre usa la pantalla completa.
- Se refresca cada 16 ms en vez de cada 48. Los tiempos de caída y media son los mismos.
- No lee presets guardados con el VST2 original.

## Seguridad

No hay contraseña ni cifrado: cualquiera en tu Wi-Fi puede conectarse a la app o cambiar los ajustes de dibujo. Úsalo en una red de confianza. Por la red van niveles de espectro, no audio.

## Compilar

- Plugin: `cmake -B build && cmake --build build --config Release`
- iPad: con [Theos](https://theos.dev) y la iPhoneOS9.3.sdk, `python3 ipad/fix-sdk.py $THEOS/sdks/iPhoneOS9.3.sdk` una vez y luego `make -C ipad package FINALPACKAGE=1`

GitHub Actions compila los dos en cada push. El protocolo está descrito en `plugin/src/Link.h`.

## Licencia

El código es MIT. El plugin compilado enlaza [JUCE 8](https://juce.com), que se usa aquí bajo AGPLv3, así que el binario se distribuye con esas condiciones.
