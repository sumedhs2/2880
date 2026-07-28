#include <ld2410.h>

#define MONITOR_SERIAL Serial    // USB UART0
#define RADAR_SERIAL Serial3    // UART3: PC6 (RX), PC7 (TX)

#include <ld2410.h>

ld2410 radar;

uint32_t lastReading = 0;
bool radarConnected = false;

void setup(void)
{
  MONITOR_SERIAL.begin(115200);   // USB serial for debug
  delay(100);

  RADAR_SERIAL.begin(115200);     // Radar UART (LD2410)
  delay(500);

  MONITOR_SERIAL.println(F("\nConnect LD2410:"));
  MONITOR_SERIAL.println(F(" - LD2410 TX -> PC6 (Tiva RX3)"));
  MONITOR_SERIAL.println(F(" - LD2410 RX -> PC7 (Tiva TX3)"));
  MONITOR_SERIAL.print(F("LD2410 radar sensor initialising: "));

  if (radar.begin(RADAR_SERIAL))
  {
    MONITOR_SERIAL.println(F("OK"));
    MONITOR_SERIAL.print(F("LD2410 firmware version: "));
    MONITOR_SERIAL.print(radar.firmware_major_version);
    MONITOR_SERIAL.print('.');
    MONITOR_SERIAL.print(radar.firmware_minor_version);
    MONITOR_SERIAL.print('.');
    MONITOR_SERIAL.println(radar.firmware_bugfix_version, HEX);
  }
  else
  {
    MONITOR_SERIAL.println(F("not connected"));
  }
}

void loop()
{
  radar.read();

  if (radar.isConnected() && millis() - lastReading > 1000)
  {
    lastReading = millis();
    if (radar.presenceDetected())
    {
      if (radar.stationaryTargetDetected())
      {
        MONITOR_SERIAL.print(F("Stationary target: "));
        MONITOR_SERIAL.print(radar.stationaryTargetDistance());
        MONITOR_SERIAL.print(F("cm energy:"));
        MONITOR_SERIAL.print(radar.stationaryTargetEnergy());
        MONITOR_SERIAL.print(' ');
      }

      if (radar.movingTargetDetected())
      {
        MONITOR_SERIAL.print(F("Moving target: "));
        MONITOR_SERIAL.print(radar.movingTargetDistance());
        MONITOR_SERIAL.print(F("cm energy:"));
        MONITOR_SERIAL.print(radar.movingTargetEnergy());
      }
      MONITOR_SERIAL.println();
    }
    else
    {
      MONITOR_SERIAL.println(F("No target"));
    }
  }
}
