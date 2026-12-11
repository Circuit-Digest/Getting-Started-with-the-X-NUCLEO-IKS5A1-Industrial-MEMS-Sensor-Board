# X-NUCLEO-IKS5A1 Live Sensor Dashboard

Read all five MEMS sensors on the STMicroelectronics **X-NUCLEO-IKS5A1** with a **NUCLEO-U083RC**, and view them live in a web dashboard: a 3D model of the board that tilts with the real one, a virtual compass, an impact gauge, motion detection, height from air pressure, and live graphs.

The Arduino sketch streams one line of JSON over USB 20 times a second. The dashboard is a single HTML file that reads it through the browser's Web Serial API, so there is nothing to install on the computer.

📖 Full write-up: *[CircuitDigest article link]*
🎥 Video: *[YouTube link]*

![Web dashboard showing live data from all five X-NUCLEO-IKS5A1 sensors](images/dashboard.png)

---

## What's in this repo

```
├── Code/IKS5A1_Dashboard/
│   └── IKS5A1_Dashboard.ino   # Arduino sketch for the NUCLEO-U083RC
├── dashboard/
│   └── IKS5A1_Dashboard.html  # Web dashboard (open in Chrome or Edge)
├── images/                    # Screenshots used in this README
└── README.md
```

The `.ino` file must stay inside a folder with the same name (`IKS5A1_Dashboard`), otherwise the Arduino IDE will ask to move it.

## Hardware

| Item | Notes |
| --- | --- |
| X-NUCLEO-IKS5A1 | Industrial MEMS sensor expansion board (kit with the STEVAL-MKIGI07A add-on) |
| NUCLEO-U083RC | STM32U083RC Nucleo-64 board with on-board STLINK-V2EC |
| USB Type-C cable | Powers and programs the Nucleo, and carries the serial data |

Leave **every jumper on the X-NUCLEO-IKS5A1 in its factory position** (standard I²C mode, sensors at 1.8 V, JP7 at 1.8 V). The sketch relies on the default I²C addresses set by the board's solder bridges.

### Sensors used

| Sensor | Board ref | Type | Used for |
| --- | --- | --- | --- |
| ISM6HG256X | U4 | 6-axis IMU with low-g and high-g accelerometer | Impact gauge (high-g, ±256 g), acceleration bars |
| ISM330IS | U8 | 6-axis IMU with ISPU | 3D tilt, angular rate graph, compass tilt correction |
| IIS2DULPX | U5 | Ultralow-power accelerometer | Still / Moving detection |
| IIS2MDC | U7 | 3-axis magnetometer | Virtual compass |
| ILPS22QS | U6 | Barometric pressure sensor | Pressure, temperature, relative height |

## Arduino IDE setup

Tested with Arduino IDE 2 on macOS and STM32 core **3.1.0**. The NUCLEO-U083RC is supported from core version 2.9.0.

1. **Add the STM32 boards URL.** Open **Arduino IDE → Settings** (**File → Preferences** on Windows and Linux) and add this to *Additional boards manager URLs*:

   ```
   https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json
   ```

2. **Install the core.** In **Boards Manager**, install **STM32 MCU based boards** by STMicroelectronics. It also downloads the ARM compiler (a few hundred MB), so keep the IDE open until it finishes.

3. **Select the board** in the **Tools** menu:

   | Setting | Value |
   | --- | --- |
   | Board | STM32 MCU based boards → Nucleo-64 |
   | Board part number | Nucleo U083RC |
   | U(S)ART support | Enabled (generic 'Serial') |
   | Upload method | Mass Storage (or STM32CubeProgrammer (SWD)) |
   | Port | STLink Virtual COM Port |

4. **Install the libraries.** In **Library Manager**, install **STM32duino X-NUCLEO-IKS5A1** and choose **Install all**, which adds:
   - STM32duino ISM6HG256X
   - STM32duino ISM330IS
   - STM32duino IIS2DULPX
   - STM32duino IIS2MDC
   - STM32duino ILPS22QS

5. **Upload.** Open `IKS5A1_Dashboard/IKS5A1_Dashboard.ino` and click **Upload**. The user LED on the Nucleo blinks while the sketch runs.

## Using the dashboard

1. Close the Arduino Serial Monitor (only one program can use the serial port at a time).
2. Open `dashboard/IKS5A1_Dashboard.html` in **Chrome** or **Edge** on a desktop. Web Serial does not work in Safari or Firefox.
3. Click **Connect board** and choose the **STLink Virtual COM Port**.

All five sensor badges in the top bar turn green when their sensor responds, and the status shows about 20 samples per second. The page works offline: its fonts, 3D library and board image are built into the file.

| Panel | Sensor | What it shows |
| --- | --- | --- |
| Tilt | ISM330IS | 3D model that rolls and pitches with the board, plus roll and pitch angles |
| Heading | IIS2MDC + ISM330IS | Tilt-corrected compass with a 10-second calibration |
| Impact | ISM6HG256X high-g | Gauge with peak marker and a count of hits above 3 g |
| Motion | IIS2DULPX | Still or Moving |
| Height | ILPS22QS | Height relative to *Set zero*, plus pressure and temperature |
| Angular rate | ISM330IS | 10-second graph of rotation on X, Y and Z |
| Acceleration | ISM6HG256X low-g | Live X, Y and Z bars and gyro readings |

### Settings for your board

Near the top of the dashboard's main `<script>` block:

```js
const MAG_MAP   = { x:[0, 1], y:[1, 1], z:[2, 1] };  // remap magnetometer axes if the compass is off
const HEADING_OFFSET = 0;                            // degrees, e.g. local magnetic declination
const TILT_SIGN = { roll: -1, pitch: 1 };            // flip to match the 3D model to your board
const MOVING_MG = 15;                                // still/moving threshold
```

- If the 3D model tilts the wrong way on one axis, flip that axis in `TILT_SIGN`. On our board, roll needed `-1`.
- Click **Calibrate** and turn the board slowly in every direction for 10 seconds for an accurate heading. The calibration is saved in the browser.

## Serial data format

One JSON line every 50 ms at 115200 baud:

```json
{"t":10250,"a1":[12,-20,991],"g1":[3,-1,0],"hg":1004,"a2":[15,-25,985],"g2":[2,0,-1],"a3":[12,-18,1001],"m":[210,-35,-401],"p":101325,"tc":2650,"ok":31}
```

| Field | Sensor | Value | Unit |
| --- | --- | --- | --- |
| `t` | — | Time since start | ms |
| `a1`, `g1` | ISM6HG256X | Low-g acceleration, angular rate | mg, dps × 10 |
| `hg` | ISM6HG256X | Peak high-g magnitude since the last line | mg |
| `a2`, `g2` | ISM330IS | Acceleration, angular rate | mg, dps × 10 |
| `a3` | IIS2DULPX | Acceleration | mg |
| `m` | IIS2MDC | Magnetic field | mGauss |
| `p` | ILPS22QS | Pressure | Pa |
| `tc` | ILPS22QS | Temperature | °C × 100 |
| `ok` | — | Sensors that started: bit 0 ISM6HG256X, 1 ISM330IS, 2 IIS2DULPX, 3 IIS2MDC, 4 ILPS22QS | bitmask |

The sample line above only illustrates the format. You can also watch the raw lines in the Arduino Serial Monitor at 115200 baud.

## Troubleshooting

| Problem | Fix |
| --- | --- |
| `fork/exec .../arm-none-eabi-g++: no such file or directory` | The compiler download did not finish. Remove **STM32 MCU based boards** in Boards Manager and install it again. |
| No USB drive appears for Mass Storage upload | Update the ST-LINK firmware with STM32CubeProgrammer to a mode with Debug + Mass storage + VCP, or use the STM32CubeProgrammer (SWD) upload method. |
| A sensor badge stays red | That sensor did not answer at start-up. Check that the shield is fully seated and all JP3, JP4 and JP5 shunts are in place, then press RESET on the Nucleo. |
| Connect board shows no port, or the port is busy | Close the Arduino Serial Monitor and any other serial terminal. |
| Nothing happens on Connect board | Use Chrome or Edge on a desktop. |

## Going further

- **STM32CubeIDE**: ST's free IDE for STM32, with full debugging through the on-board ST-LINK.
- **X-CUBE-MEMS1**: ST's sensor software package for STM32Cube, with drivers and motion algorithms for the X-NUCLEO-IKS5A1.
- **MEMS Studio**: ST's desktop tool for live sensor data and for designing machine learning core and finite state machine programs.

## References

- [X-NUCLEO-IKS5A1 product page](https://www.st.com/en/evaluation-tools/x-nucleo-iks5a1.html) and user manual UM3550
- [NUCLEO-U083RC product page](https://www.st.com/en/evaluation-tools/nucleo-u083rc.html) and user manual UM3256
- [STM32duino Arduino core](https://github.com/stm32duino/Arduino_Core_STM32)
- [STM32duino X-NUCLEO-IKS5A1 library](https://github.com/stm32duino/X-NUCLEO-IKS5A1)

## License

*[Add your license here.]* The dashboard embeds [three.js](https://threejs.org) (MIT License) and the [Archivo](https://fonts.google.com/specimen/Archivo) font (SIL Open Font License).
