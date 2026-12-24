# Seven Phases Remote

Port del [Seven Phases Spectrum Analyzer](https://github.com/netphoria/spectrum-analyzer)
(Max Mikhailov, MIT) partido en plugin y pantalla remota:

- **Plugin VST3** (Windows, 64 bits): analiza el audio de la pista. No lo modifica.
- **App nativa para iPad** (iOS 9, armv7, con jailbreak): dibuja el espectro y tiene todos los ajustes.
- **App para Android** (5.0 o superior): lo mismo, en teléfono o tableta, en horizontal o vertical.

Las apps y la ventana del plugin salen en español o inglés según el idioma del dispositivo.

El motor es el banco de filtros original, no una FFT. `tests/compare.sh` lo compara con el código original.

## Instalar

1. **PC:** copia la carpeta `Seven Phases Remote.vst3` a `C:\Program Files\Common Files\VST3` y vuelve a escanear plugins en el DAW.
2. **iPad:** copia el `.deb` e instálalo (cambia `IP_DEL_IPAD`):

   ```
   scp -O -oHostKeyAlgorithms=+ssh-rsa com.estudio.sevenphases_0.2.0_iphoneos-arm.deb root@IP_DEL_IPAD:/var/root/
   ```

   ```
   ssh -oHostKeyAlgorithms=+ssh-rsa root@IP_DEL_IPAD "dpkg -i /var/root/com.estudio.sevenphases_0.2.0_iphoneos-arm.deb"
   ```

3. **Android:** abre el `.apk` en el teléfono y permite instalar apps de ese origen. Si al actualizar dice que hay un conflicto, desinstala la anterior: los ajustes no se pierden, están en el PC.
4. Abre la app y carga el plugin en una pista. Con los dos en la misma red se encuentran solos. Si no, escribe la IP que muestra la app en la ventana del plugin. Si tienes el iPad y Android abiertos a la vez, se usa el primero que contesta; con la IP eliges cuál.

## Usar la app

| Gesto | Acción |
|---|---|
| Un toque | Barra con Ajustes, Congelar y Reiniciar |
| Doble toque | Reiniciar picos y medias |
| Mantener y arrastrar | Leer frecuencia y nivel |

En **Ajustes > Este dispositivo** se elige si la pantalla se mantiene encendida y si se ve el porcentaje de batería (arriba a la izquierda; con rayo si está cargando, en rojo al 20 % o menos).

Los ajustes del analizador se guardan con el proyecto del DAW y se pueden automatizar. Con varias pistas, la app muestra la primera que se conecta; las demás esperan.

## Diferencias con el original

- Tiene un preset más, *Logic*, parecido al analizador de Logic.
- No está *Use presets to manage display size*: la app siempre usa la pantalla completa.
- Se refresca cada 16 ms en vez de cada 48. Los tiempos de caída y media son los mismos.
- No lee presets guardados con el VST2 original.

## Seguridad

No hay contraseña ni cifrado: cualquiera en tu Wi-Fi puede conectarse a la app o cambiar los ajustes de dibujo. Úsalo en una red de confianza. Por la red van niveles de espectro, no audio.

## Compilar

- Plugin: `cmake -B build && cmake --build build --config Release`
- iPad: con [Theos](https://theos.dev) y la iPhoneOS9.3.sdk, `python3 ipad/fix-sdk.py $THEOS/sdks/iPhoneOS9.3.sdk` una vez y luego `make -C ipad package FINALPACKAGE=1`
- Android: `cd android && ./gradlew assembleRelease`

GitHub Actions compila todo en cada push. El protocolo está descrito en `plugin/src/Link.h`.

## Licencia

El código es MIT. El plugin compilado enlaza [JUCE 8](https://juce.com), que se usa aquí bajo AGPLv3, así que el binario se distribuye con esas condiciones.
