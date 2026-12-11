/*
  IKS5A1_Dashboard.ino
  --------------------------------------------------------------------------
  NUCLEO-U083RC + X-NUCLEO-IKS5A1  ->  live web dashboard (USB serial, JSON)

  Reads all five sensors on the X-NUCLEO-IKS5A1 and streams one JSON line
  20 times a second over the ST-LINK virtual COM port. Open
  IKS5A1_Dashboard.html in Chrome or Edge, click Connect, pick the
  "STMicroelectronics STLink Virtual COM Port".

  Sensors
    ISM6HG256X  low-g accel + gyro + high-g accel (impact meter)
    ISM330IS    accel + gyro (3D tilt, gyro chart, compass tilt compensation)
    IIS2DULPX   ultralow-power accel (still / moving)
    IIS2MDC     magnetometer (virtual compass)
    ILPS22QS    pressure + temperature (relative altitude)

  Arduino IDE setup
    1. Boards Manager: "STM32 MCU based boards" (STMicroelectronics) 2.9.0 or newer
    2. Tools > Board: "Nucleo-64", Tools > Board part number: "Nucleo U083RC"
    3. Library Manager: "STM32duino X-NUCLEO-IKS5A1" (installs the 5 sensor libraries)
    4. Shield jumpers: default standard I2C mode (see the X-NUCLEO-IKS5A1 user manual)

  JSON fields (one line per sample)
    t   : millis()
    a1  : ISM6HG256X accel [mg]        g1 : ISM6HG256X gyro [dps x10]
    hg  : ISM6HG256X high-g peak magnitude since last line [mg]
    a2  : ISM330IS accel [mg]          g2 : ISM330IS gyro [dps x10]
    a3  : IIS2DULPX accel [mg]
    m   : IIS2MDC magnetic field [mGauss]
    p   : pressure [Pa]                tc : temperature [degC x100]
    ok  : bitmask of sensors that initialised (bit0..4 in the order above)
*/

#include <Wire.h>
#include <ISM6HG256XSensor.h>
#include <ISM330ISSensor.h>
#include <IIS2DULPXSensor.h>
#include <IIS2MDCSensor.h>
#include <ILPS22QSSensor.h>

#define DEV_I2C     Wire
#define SerialPort  Serial          // LPUART1 -> ST-LINK virtual COM port

const uint32_t SEND_PERIOD_MS = 50; // 20 lines per second

ISM6HG256XSensor ImuHG(&DEV_I2C);
ISM330ISSensor   Imu(&DEV_I2C);
IIS2DULPXSensor  AccULP(&DEV_I2C);
IIS2MDCSensor    Mag(&DEV_I2C);
ILPS22QSSensor   Baro(&DEV_I2C);

enum { OK_HG = 1, OK_IS = 2, OK_ULP = 4, OK_MAG = 8, OK_BARO = 16 };
uint8_t okMask = 0;

uint32_t lastSend = 0;
float    hgPeak   = 0;              // peak high-g magnitude in this window [mg]

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  SerialPort.begin(115200);

  DEV_I2C.begin();
  DEV_I2C.setClock(400000);         // fast mode: lets the loop sample high-g often

  // ISM6HG256X: low-g accel + gyro, plus the high-g channel for impacts
  if (ImuHG.begin() == ISM6HG256X_OK) {
    ImuHG.Enable_X();
    ImuHG.Enable_G();
    ImuHG.Set_HG_X_FullScale(256);          // 32 / 64 / 128 / 256 g
    ImuHG.Set_HG_X_OutputDataRate(480.0f);  // lowest high-g ODR
    ImuHG.Enable_HG_X();
    okMask |= OK_HG;
  }

  // ISM330IS: accel + gyro
  if (Imu.begin() == ISM330IS_OK) {
    Imu.Enable_X();
    Imu.Enable_G();
    okMask |= OK_IS;
  }

  // IIS2DULPX: ultralow-power accel
  if (AccULP.begin() == IIS2DULPX_OK) {
    AccULP.Enable_X();
    okMask |= OK_ULP;
  }

  // IIS2MDC: magnetometer
  if (Mag.begin() == IIS2MDC_OK) {
    Mag.Enable();
    okMask |= OK_MAG;
  }

  // ILPS22QS: pressure + temperature
  if (Baro.begin() == ILPS22QS_OK) {
    Baro.Enable();
    okMask |= OK_BARO;
  }
}

// Print "key":[x,y,z],
static void printAxes(const char *key, int32_t x, int32_t y, int32_t z) {
  SerialPort.print('"'); SerialPort.print(key); SerialPort.print("\":[");
  SerialPort.print(x); SerialPort.print(',');
  SerialPort.print(y); SerialPort.print(',');
  SerialPort.print(z); SerialPort.print("],");
}

void loop() {
  // 1) Sample the high-g channel as often as possible so short impacts
  //    are not missed between JSON lines. Keep only the peak magnitude.
  if (okMask & OK_HG) {
    ISM6HG256X_Axes_t h;
    if (ImuHG.HG_X_GetAxes(&h) == ISM6HG256X_OK) {
      float mag = sqrtf((float)h.x * h.x + (float)h.y * h.y + (float)h.z * h.z);
      if (mag > hgPeak) hgPeak = mag;
    }
  }

  // 2) Every SEND_PERIOD_MS, read everything else and send one JSON line.
  uint32_t now = millis();
  if (now - lastSend < SEND_PERIOD_MS) return;
  lastSend = now;

  ISM6HG256X_Axes_t a1 = {0, 0, 0}, g1 = {0, 0, 0};
  ISM330IS_Axes_t   a2 = {0, 0, 0}, g2 = {0, 0, 0};
  IIS2DULPX_Axes_t  a3 = {0, 0, 0};
  int32_t m[3] = {0, 0, 0};
  float pressure = 0, temperature = 0;

  if (okMask & OK_HG)   { ImuHG.Get_X_Axes(&a1); ImuHG.Get_G_Axes(&g1); }
  if (okMask & OK_IS)   { Imu.Get_X_Axes(&a2);   Imu.Get_G_Axes(&g2); }
  if (okMask & OK_ULP)  { AccULP.Get_X_Axes(&a3); }
  if (okMask & OK_MAG)  { Mag.GetAxes(m); }
  if (okMask & OK_BARO) { Baro.GetPressure(&pressure); Baro.GetTemperature(&temperature); }

  // Gyro libraries return mdps; send dps x10 to keep lines short.
  SerialPort.print("{\"t\":"); SerialPort.print(now); SerialPort.print(',');
  printAxes("a1", a1.x, a1.y, a1.z);
  printAxes("g1", g1.x / 100, g1.y / 100, g1.z / 100);
  SerialPort.print("\"hg\":"); SerialPort.print((int32_t)hgPeak); SerialPort.print(',');
  printAxes("a2", a2.x, a2.y, a2.z);
  printAxes("g2", g2.x / 100, g2.y / 100, g2.z / 100);
  printAxes("a3", a3.x, a3.y, a3.z);
  printAxes("m",  m[0], m[1], m[2]);
  SerialPort.print("\"p\":");  SerialPort.print((int32_t)(pressure * 100.0f));    // hPa -> Pa
  SerialPort.print(",\"tc\":"); SerialPort.print((int32_t)(temperature * 100.0f));
  SerialPort.print(",\"ok\":"); SerialPort.print(okMask);
  SerialPort.println('}');

  hgPeak = 0;
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));   // heartbeat
}
