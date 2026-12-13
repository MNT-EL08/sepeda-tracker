#include "nmea_parser.h"
//#include "gps_validate.h"
NmeaReader reader;
GpsFix fix;

void setup() {
  Serial.begin(9600);
  nmea_init(&reader);
}

void loop() {
  if (Serial.available()) {
    char line[NMEA_BUF_LEN];
    size_t n = Serial.readBytesUntil('\n', line, NMEA_BUF_LEN - 1);
    line[n] = '\0';
    uint8_t ready;
    nmea_feed_line(&reader, line, &fix, &ready);
    if (ready) {
      //gps_validate(&fix);
    }
  }
}