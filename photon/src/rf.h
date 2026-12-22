#ifndef RF_H
#define RF_H

#include "Particle.h"

constexpr int RF_RECV_PIN = D3;
constexpr int RF_SEND_PIN = D4;
constexpr int RF_MAX_DATA = 64;
constexpr int RF_EEPROM_ADDR = 1024; // IR data is held from 0-512, leave a gap in case it grows.

constexpr uint16_t RF_DEFAULT_PULSE_LENGTH = 180;  // Used for slots recorded before the pulse length was stored.

typedef struct {
  uint8_t protocol;
  uint8_t bits;
  uint16_t pulse_length;  // Microseconds.  Occupies what used to be padding, so the struct is still 8 bytes.
  uint32_t value;
} RFdata;

static_assert(sizeof(RFdata) == 8, "RFdata layout must not change; existing EEPROM slots depend on it.");

int func_rf_dump(String data);
int func_rf_erase(String data);
int func_rf_recv(String data);
int func_rf_send(String data);
void rf_setup();
void rf_loop();

#endif // RF_H
