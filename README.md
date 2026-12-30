# Remote Analyzer

**English** | [Español](README.es.md)

Your DAW's spectrum analyzer on an iPad or Android screen, over Wi-Fi. It is a port of the [Seven Phases Spectrum Analyzer](https://github.com/netphoria/spectrum-analyzer): a VST3 plugin analyzes the track on your PC, and a native app draws it and holds all the settings.

[![Download](https://img.shields.io/badge/Download-latest-2EA44F?style=for-the-badge&logo=github&logoColor=white)](https://github.com/juanitoduran171/SpectrumAnalizerRemote/releases/latest) [![Buy me a beer with PayPal](https://img.shields.io/badge/%F0%9F%8D%BA%20Buy%20me%20a%20beer-PayPal-0070BA?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/juanitoduranp)

![Spectrum on an Android phone](images/spectrum.png)

## What you need

| What | Requirement |
|---|---|
| **PC** | 64-bit Windows and a DAW that loads VST3 (tested in FL Studio) |
| **iPad** | iOS 9 with jailbreak (tested on an iPad 2) |
| **Android** | Android 5.0 or later, phone or tablet |
| **Network** | PC and device on the same Wi-Fi |

No DAW? The **PC app** sends whatever is playing on Windows, or an audio input on Windows and Mac.

No PC? Both apps can also analyze the device’s **microphone**.

You only need one of the two device apps. They show up in English or Spanish, depending on the device language.

## Install

### 1. The plugin on your PC

1. Download and unzip the Windows file.
2. Copy the `Remote Analyzer.vst3` folder to `C:\Program Files\Common Files\VST3`.
3. If you had the older version, delete `Seven Phases Remote.vst3` from that folder: it is the same plugin under its previous name.
4. Rescan plugins in your DAW. In FL Studio: **Options > Manage plugins > Find installed plugins**.

### 1b. Without a DAW: the PC or Mac app

- **Windows:** unzip `Remote-Analyzer-App-Windows.zip` and open `Remote Analyzer.exe`. It analyzes the desktop audio by default. It is not signed, so Windows may warn you: **More info > Run anyway**.
- **Mac (10.13 or later):** unzip `Remote-Analyzer-App-Mac.zip` and move the app to Applications. It is not signed with an Apple account: open it once, then allow it in **System Settings > Privacy & Security > Open Anyway**. It analyzes the input you choose. To analyze what the Mac plays, use a virtual device such as [BlackHole](https://github.com/ExistentialAudio/BlackHole) as the input.

Programs that use their own ASIO driver bypass Windows audio, so the desktop capture cannot hear them. Use the plugin there.

### 1c. Winamp

1. Close Winamp and put `dsp_remoteanalyzer.dll` in its `Plugins` folder, normally `C:\Program Files (x86)\Winamp\Plugins`.
2. Open Winamp and go to **Options > Preferences > Plug-ins > DSP/Effect**. Pick **Remote Analyzer**.
3. **Configure** shows the connection window, in case you need to type the device IP.

It follows Winamp's output clock, so the spectrum matches what you hear. Winamp runs one DSP plugin at a time.

### 2a. The app on Android

Open the `.apk` on the device and allow installing apps from that source. If an update reports a conflict, uninstall the old version first: analyzer settings are stored on the PC and are not lost.

### 2b. The app on iPad

With OpenSSH installed on the iPad, put [`instalar-ipad.cmd`](ipad/instalar-ipad.cmd) next to the `.deb` and double-click it. It installs, updates or uninstalls (its prompts are in Spanish). There is no X on the icon because the app is a system package.

To do it by hand, run these from the folder that has the `.deb` (replace `IPAD_IP`):

```
scp -O -oHostKeyAlgorithms=+ssh-rsa com.estudio.sevenphases_0.4.1_iphoneos-arm.deb root@IPAD_IP:/var/root/
```

```
ssh -oHostKeyAlgorithms=+ssh-rsa root@IPAD_IP "dpkg -i /var/root/com.estudio.sevenphases_0.4.1_iphoneos-arm.deb"
```

## Use

1. Open **Remote Analyzer** on the device.
2. Load **Remote Analyzer** on a track, or on the master to see the whole mix.
3. Press play. They find each other on their own.

| Gesture | Action |
|---|---|
| Tap | Show or hide the bar with Settings, Freeze and Reset |
| Double tap | Reset peaks and averages |
| Hold and drag | Read frequency and level |

### Notes

The plugin window has a **notes** pad. What you write is saved with the DAW project. If there are notes, a message icon shows next to the battery on the device: tap it to read them.

### With the microphone

When no PC is connected, the app can analyze what the device hears.

- **By hand:** tap **Use the microphone** on the waiting screen.
- **Automatic:** turn on **Settings > This device > Microphone when not connected**. It starts a few seconds after the PC goes away.
- **It turns off by itself when the PC connects.** Until then, the IP to connect to is shown at the top right.
- **Microphone gain** moves the whole spectrum up or down. Levels are relative: this is not a calibrated sound level meter, and what you see includes the response of the microphone itself.
- The microphone has its own settings and color schemes, stored on the device.
- Audio is never recorded or sent anywhere, and the app stops listening when you leave it.

### Settings

<img src="images/settings-en.png" width="720" alt="Settings panel">

- **Presets**: the original ones, plus **Logic**, similar to Logic's analyzer.
- **Settings**: channel, bands per octave, range, peak, peak hold and average. **This device** has the microphone, *Show battery* and *Keep screen on*: always, only while the PC is connected, or never.
- **Wake screen when the PC connects** (in *This device*, off by default): leave the app open and the screen turns on when the plugin connects.
  - **Android:** works with the screen off or locked, even if you turned it off with the button. It uses a bit more battery while waiting.
  - **iPad:** after 2 minutes with no PC and no touches, the app goes black at minimum brightness instead of locking. If you lock it with the button it cannot wake, because iOS freezes the app.
- **Colors**: every color, and your own saved schemes.

Analyzer settings are saved with the DAW project and can be automated.

![Logic preset](images/logic.png)

## If it doesn't connect

- Check that the PC and the device are on the same Wi-Fi. Guest networks often keep devices apart.
- When it is not connected, the app shows its IP in large type. Type it in the plugin window.
- **iPad and Android open at once:** the first to answer is used. Type an IP in the plugin to choose.
- **Plugin on several tracks:** the app shows the first one to connect; the others wait.

## Good to know

- The plugin does not change your audio. Only spectrum levels and your notes travel over the network, never audio.
- There is no password or encryption: anyone on your Wi-Fi can connect to the app. Use it on a network you trust.
- It uses the original's filter bank, not an FFT. `tests/compare.sh` checks it against the original code.
- It redraws every 16 ms instead of 48, with the same decay and average times.
- It cannot read presets saved with the original VST2, and *Use presets to manage display size* is gone: the app is always full screen.

## Build

- Plugin: `cmake -B build && cmake --build build --config Release`
- iPad: with [Theos](https://theos.dev) and iPhoneOS9.3.sdk, run `python3 ipad/fix-sdk.py $THEOS/sdks/iPhoneOS9.3.sdk` once, then `make -C ipad package FINALPACKAGE=1`
- PC or Mac app: `cmake --build build --config Release --target RemoteAnalyzerApp`
- Winamp: `cmake -B build32 -A Win32 && cmake --build build32 --config Release --target dsp_remoteanalyzer`
- Android: `cd android && ./gradlew assembleRelease`

GitHub Actions builds everything on each push. The protocol is described in `plugin/src/Link.h`.

## Credits and license

Based on the [Seven Phases Spectrum Analyzer](https://github.com/netphoria/spectrum-analyzer) by Max Mikhailov (MIT). The code here is MIT too. The compiled plugin links [JUCE 8](https://juce.com) under AGPLv3, so the binary is distributed under those terms.

It is free. Donations are optional and unlock nothing. Not affiliated with Apple or Image-Line.
