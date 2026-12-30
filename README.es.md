# Remote Analyzer

[English](README.md) | **Español**

El analizador de espectro de tu DAW en la pantalla de un iPad o un Android, por Wi-Fi. Es un port del [Seven Phases Spectrum Analyzer](https://github.com/netphoria/spectrum-analyzer): un plugin VST3 analiza la pista en el PC, y una app nativa la dibuja y tiene todos los ajustes.

[![Descargar](https://img.shields.io/badge/Descargar-%C3%BAltima%20versi%C3%B3n-2EA44F?style=for-the-badge&logo=github&logoColor=white)](https://github.com/juanitoduran171/SpectrumAnalizerRemote/releases/latest) [![Cómprame una cerveza por PayPal](https://img.shields.io/badge/%F0%9F%8D%BA%20C%C3%B3mprame%20una%20cerveza-PayPal-0070BA?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/juanitoduranp)

![Espectro en un teléfono Android](images/spectrum.png)

## Qué necesitas

| Qué | Requisito |
|---|---|
| **PC** | Windows de 64 bits y un DAW que cargue VST3 (probado en FL Studio) |
| **iPad** | iOS 9 con jailbreak (probado en un iPad 2) |
| **Android** | Android 5.0 o superior, teléfono o tableta |
| **Red** | El PC y el dispositivo en la misma Wi-Fi |

¿Sin DAW? La **app de PC** envía lo que suena en Windows, o una entrada de audio en Windows y Mac.

¿Sin PC? Las dos apps también analizan el **micrófono** del dispositivo.

Solo necesitas una de las dos apps de dispositivo. Salen en español o inglés según el idioma del dispositivo.

## Instalación

### 1. El plugin en el PC

1. Descarga y descomprime el archivo de Windows.
2. Copia la carpeta `Remote Analyzer.vst3` a `C:\Program Files\Common Files\VST3`.
3. Si tenías la versión anterior, borra `Seven Phases Remote.vst3` de esa carpeta: es el mismo plugin con el nombre viejo.
4. Vuelve a escanear los plugins en tu DAW. En FL Studio: **Options > Manage plugins > Find installed plugins**.

### 1b. Sin DAW: la app para PC o Mac

- **Windows:** descomprime `Remote-Analyzer-App-Windows.zip` y abre `Remote Analyzer.exe`. Por defecto analiza el audio del escritorio. No está firmada, así que Windows puede avisar: **Más información > Ejecutar de todas formas**.
- **Mac (10.13 o superior):** descomprime `Remote-Analyzer-App-Mac.zip` y pasa la app a Aplicaciones. No está firmada con una cuenta de Apple: ábrela una vez y luego permítela en **Ajustes del Sistema > Privacidad y seguridad > Abrir igualmente**. Analiza la entrada que elijas. Para analizar lo que suena en el Mac, usa como entrada un dispositivo virtual como [BlackHole](https://github.com/ExistentialAudio/BlackHole).

Los programas que usan su propio driver ASIO se saltan el audio de Windows, y la captura del escritorio no los oye. Ahí usa el plugin.

### 1c. Winamp

1. Cierra Winamp y pon `dsp_remoteanalyzer.dll` en su carpeta `Plugins`, normalmente `C:\Program Files (x86)\Winamp\Plugins`.
2. Abre Winamp y ve a **Options > Preferences > Plug-ins > DSP/Effect**. Elige **Remote Analyzer**.
3. **Configure** muestra la ventana de conexión, por si necesitas escribir la IP del dispositivo.

Sigue el reloj de salida de Winamp, así que el espectro va a la par de lo que oyes. Winamp usa un solo plugin DSP a la vez.

### 2a. La app en Android

Abre el `.apk` en el dispositivo y permite instalar apps de ese origen. Si al actualizar dice que hay un conflicto, desinstala antes la versión anterior: los ajustes del analizador están en el PC y no se pierden.

### 2b. La app en el iPad

Con OpenSSH instalado en el iPad, pon [`instalar-ipad.cmd`](ipad/instalar-ipad.cmd) junto al `.deb` y ábrelo con doble clic. Instala, actualiza o desinstala. El icono no muestra la X porque la app es un paquete del sistema.

Para hacerlo a mano, ejecuta esto desde la carpeta donde está el `.deb` (cambia `IP_DEL_IPAD`):

```
scp -O -oHostKeyAlgorithms=+ssh-rsa com.estudio.sevenphases_0.4.1_iphoneos-arm.deb root@IP_DEL_IPAD:/var/root/
```

```
ssh -oHostKeyAlgorithms=+ssh-rsa root@IP_DEL_IPAD "dpkg -i /var/root/com.estudio.sevenphases_0.4.1_iphoneos-arm.deb"
```

## Uso

1. Abre **Remote Analyzer** en el dispositivo.
2. Carga **Remote Analyzer** en una pista, o en el máster para ver toda la mezcla.
3. Dale a reproducir. Se encuentran solos.

| Gesto | Acción |
|---|---|
| Un toque | Mostrar u ocultar la barra con Ajustes, Congelar y Reiniciar |
| Doble toque | Reiniciar picos y promedios |
| Mantener y arrastrar | Leer frecuencia y nivel |

### Notas

La ventana del plugin tiene un cuaderno de **notas**. Lo que escribas se guarda con el proyecto del DAW. Si hay apuntes, en el dispositivo aparece un icono de mensaje junto a la batería: tócalo para leerlos.

### Con el micrófono

Cuando no hay un PC conectado, la app puede analizar lo que oye el dispositivo.

- **A mano:** toca **Usar el micrófono** en la pantalla de espera.
- **Automático:** activa **Ajustes > Este dispositivo > Micrófono sin conexión**. Se enciende a los pocos segundos de quedarse sin PC.
- **Al conectar el PC se apaga solo.** Mientras tanto, arriba a la derecha se ve la IP a la que hay que conectarlo.
- **Ganancia del micrófono** sube o baja todo el espectro. Los niveles son relativos: no es un sonómetro calibrado, y lo que ves incluye la respuesta del propio micrófono.
- El micrófono tiene sus propios ajustes y esquemas de color, guardados en el dispositivo.
- El audio no se graba ni sale del dispositivo, y se deja de escuchar al salir de la app.

### Ajustes

<img src="images/settings-es.png" width="720" alt="Panel de ajustes">

- **Presets**: los del original, más **Logic**, parecido al analizador de Logic.
- **Ajustes**: canal, bandas por octava, rango, pico, retención de pico y promedio. En **Este dispositivo** están el micrófono, *Mostrar batería* y *Mantener pantalla encendida*: siempre, solo con conexión al PC, o no.
- **Encender la pantalla al conectar el PC** (en *Este dispositivo*, apagado de fábrica): deja la app abierta y la pantalla se enciende cuando el plugin conecta.
  - **Android:** funciona con la pantalla apagada o bloqueada, también si la apagaste con el botón. Mientras espera gasta algo más de batería.
  - **iPad:** a los 2 minutos sin PC y sin tocarlo, la app se queda en negro con el brillo al mínimo en vez de bloquearse. Si lo bloqueas con el botón no puede despertar, porque iOS congela la app.
- **Colores**: todos los colores, y tus propios esquemas guardados.

Los ajustes del analizador se guardan con el proyecto del DAW y se pueden automatizar.

![Preset Logic](images/logic.png)

## Si no conecta

- Revisa que el PC y el dispositivo estén en la misma Wi-Fi. Las redes de invitados suelen aislar los dispositivos.
- Cuando no hay conexión, la app muestra su IP en grande. Escríbela en la ventana del plugin.
- **iPad y Android abiertos a la vez:** se usa el primero que contesta. Escribe una IP en el plugin para elegir.
- **El plugin en varias pistas:** la app muestra la primera que se conecta; las demás esperan.

## Ten en cuenta

- El plugin no modifica tu audio. Por la red solo van los niveles del espectro y tus notas, nunca audio.
- No hay contraseña ni cifrado: cualquiera en tu Wi-Fi puede conectarse a la app. Úsalo en una red de confianza.
- Usa el banco de filtros del original, no una FFT. `tests/compare.sh` lo compara con el código original.
- Se redibuja cada 16 ms en vez de cada 48, con los mismos tiempos de caída y promedio.
- No lee presets guardados con el VST2 original, y no está *Use presets to manage display size*: la app siempre usa la pantalla completa.

## Compilar

- Plugin: `cmake -B build && cmake --build build --config Release`
- iPad: con [Theos](https://theos.dev) y la iPhoneOS9.3.sdk, `python3 ipad/fix-sdk.py $THEOS/sdks/iPhoneOS9.3.sdk` una vez y luego `make -C ipad package FINALPACKAGE=1`
- App para PC o Mac: `cmake --build build --config Release --target RemoteAnalyzerApp`
- Winamp: `cmake -B build32 -A Win32 && cmake --build build32 --config Release --target dsp_remoteanalyzer`
- Android: `cd android && ./gradlew assembleRelease`

GitHub Actions compila todo en cada push. El protocolo está descrito en `plugin/src/Link.h`.

## Créditos y licencia

Basado en el [Seven Phases Spectrum Analyzer](https://github.com/netphoria/spectrum-analyzer) de Max Mikhailov (MIT). El código de aquí también es MIT. El plugin compilado enlaza [JUCE 8](https://juce.com) bajo AGPLv3, así que el binario se distribuye con esas condiciones.

Es gratis. Las donaciones son opcionales y no desbloquean nada. No tiene relación con Apple ni con Image-Line.
