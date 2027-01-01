# M5StopWatch-UserDemo
M5Stack StopWatch user demo for hardware evaluation. The same firmware supports the C152 and C152-V11 touch controllers, with a multitouch test under **Settings → Diagnostics** on the V11.

## Build

### Fetch Dependencies

```bash
python3 ./fetch_repos.py
```

### Tool Chains

[ESP-IDF v5.5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32s3/index.html)

### Build

```bash
idf.py -DIDF_TARGET=esp32s3 build
```

### Flash

```bash
idf.py flash
```

## Starting in the last app
If the watch is turned off while an app is open, it starts in that app again. Hold either button while it starts to go to the app selection instead. It also starts there after a crash. The watch face app opens the last selected face.

## Watch face rotation
**Settings → Device → Watch Face** has two switches. **Auto Rotate** keeps the face upright at any angle. **Auto Flip** only turns it over when the watch hangs upside down, which needs much less drawing. With both off, the face never turns.

## Badge images
Swipe left or right, or press a button, to change the image. Double tap to start or stop a slide show, which changes the image every 10 seconds. The watch remembers whether it was on.

The image turns over when the watch hangs upside down. Turn this off in **Settings → Device → Badge → Auto Flip**.

## Badge editor over USB
While the Badge app is in edit mode the watch is also a USB network adapter (CDC-NCM), so images can be uploaded without joining its Wi-Fi. Connect the USB-C port to a computer and open <http://192.168.7.1>. No drivers are needed on macOS or Linux, and the computer keeps its normal internet connection.

The USB serial port is not available while in edit mode. It comes back when edit mode is closed, so close it before running `idf.py flash`.

To leave edit mode press either button on the watch and confirm, or use **Done** on the page. Holding both buttons leaves the Badge app right away. Turn off **Settings → Device → Badge → Edit over Wi-Fi** to edit over USB only, without starting the watch's open Wi-Fi network.

## FluidBox Integration
With genuine thanks to [omiya-bonsai](https://github.com/omiya-bonsai) for the open-source "FluidBox" fluid simulation demo for the M5Stack Stopwatch.
Incorporated into the *M5StopWatch-UserDemo* project by [Simon J. Stuart](https://github.com/LK-Simon)

## Power LED Off while Display On
Incorporated into the *M5StopWatch-UserDemo* project by [Simon J. Stuart](https://github.com/LK-Simon) the green power indicator LED will now switch off when the AMOLED display is on. This will save a small amount of power, but also eliminate the distracting green LED when it is not necessary.

## PlatformIO/PIOArduino build support
Incorporated into the *M5StopWatch-UserDemo* project by [Simon J. Stuart](https://github.com/LK-Simon) you can now load the repository folder in Visual Studio Code with either PlatformIO or PIOArduino installed, and build/upload the demo directly to your M5Stack StopWatch device.

The pinned platform requires Core 6.2 or newer. The command below uses [PIOArduino Core 6.2.0](https://pypi.org/project/pioarduino/6.2.0/).

```bash
pio run -e m5stack-stopwatch
```

See [the SDL simulator instructions](simu/README.md) for desktop builds.
