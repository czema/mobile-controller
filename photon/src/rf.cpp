#include "rf.h"
#include "RCSwitch.h"
#include "slot.h"

RCSwitch rftrans = RCSwitch();

int rf_recv_slot = -1;  // The current slot to store a RF remote value in.

void store_rf_data(int slot, uint8_t protocol, uint8_t bits, uint16_t pulse_length, uint32_t value) {
  // Write to EEPROM.
  RFdata rf = {protocol, bits, pulse_length, value};

  int addr = RF_EEPROM_ADDR + (sizeof(RFdata) * slot);
  EEPROM.put(addr, rf);  // Store
  Log.info("Stored RF data at %d (size %d * idx %d).", addr, sizeof(RFdata), slot);
}

int func_rf_dump(String data) {
  RFdata rfdata[RF_MAX_DATA];
  EEPROM.get(RF_EEPROM_ADDR, rfdata);
  Log.info("%d bytes", sizeof(rfdata));
  Log.dump(LogLevel::INFO_LEVEL, &rfdata, sizeof(rfdata));
  Log.printf(LogLevel::INFO_LEVEL, "\r\n");

  return 1;
}

int func_rf_erase(String data) {
  // Erase the RF data in this slot.
  int slot = parse_slot(data, 256);
  if (slot == 255) {
    Log.error("Cannot use this function to clear entire EEPROM.  Use `ir_erase(255)` instead.");

    return 2;
  } else if (slot < 0 || slot >= RF_MAX_DATA) {
    Log.error("func_rf_erase - Invalid slot \"%s\", expecting 0-%d.", data.c_str(), RF_MAX_DATA - 1);
    return -1;
  }

  Log.warn("func_rf_erase - Clearing slot %d.", slot);
  store_rf_data(slot, -1, -1, -1, -1);

  return 1;
}

int func_rf_recv(String data) {
  // Store the slot number and activate the RF receiver.
  // Store the protocol, bitLength, and bits in memory at this slot.

  int slot = parse_slot(data, RF_MAX_DATA);
  if (slot < 0) {
    Log.error("func_rf_recv - Invalid slot \"%s\", expecting 0-%d.", data.c_str(), RF_MAX_DATA - 1);
    return -1;
  }

  RGB.control(true);
  RGB.color(128, 0, 0);

  // Start watching for a signal.  This is non-blocking, calling `available` will let you know if a signal was received.
  // Discard any code received before now, and only then set `rf_recv_slot`; otherwise `rf_loop` could store a stale
  // code in the new slot.
  rftrans.enableReceive();
  rftrans.resetAvailable();

  rf_recv_slot = slot;

  Log.info("Watching for an RF signal, will store in slot %d.", rf_recv_slot);

  return 1;
}

int func_rf_send(String data) {
  // Lookup the slot protocol/bitLength/bits from memory.
  int slot = parse_slot(data, RF_MAX_DATA);
  if (slot < 0) {
    Log.error("func_rf_send - Invalid slot \"%s\", expecting 0-%d.", data.c_str(), RF_MAX_DATA - 1);
    return -1;
  }

  RFdata rf;
  int addr = RF_EEPROM_ADDR + (sizeof(RFdata) * slot);
  EEPROM.get(addr, rf);

  if (rf.protocol == 0xFF) {
    Log.warn("func_rf_send - Uninitialized slot.");
    return -2;
  }

  RGB.control(true);
  RGB.color(0, 255, 0);

  // Slots recorded before the pulse length was stored hold 0 or 0xFFFF here; fall back to the old fixed value.
  uint16_t pulse_length = rf.pulse_length;
  if (pulse_length == 0 || pulse_length == 0xFFFF) {
    pulse_length = RF_DEFAULT_PULSE_LENGTH;
  }

  Log.info("func_rf_send - Sending protocol: %d, length: %d, pulse: %u, value: %lu", rf.protocol, rf.bits,
           pulse_length, rf.value);

  // Send immediately, using the pulse length measured when the code was recorded.  The receiver only accepts the
  // signal if the timing matches the original remote.  Note `setProtocol(protocol)` on its own resets the pulse length
  // to that protocol's default (350us for protocol 1), so set it explicitly.
  rftrans.setProtocol(rf.protocol, pulse_length);
  rftrans.send(rf.value, rf.bits);

  RGB.control(false);

  return 1;
}

void rf_setup() {
  // Configure the receive pin.
  pinMode(RF_RECV_PIN, INPUT_PULLDOWN);
  rftrans.enableReceive(RF_RECV_PIN);

  // Configure the transmit pin and pulse length.
  rftrans.enableTransmit(RF_SEND_PIN);
  rftrans.setPulseLength(180);
}

void rf_loop() {
  // If there is data available, and we are waiting to fill a slot, write the data to the slot.
  if (rftrans.available()) {
    Log.info("Received RF data: protocol: %u, length: %u, delay: %u, value: %lu", rftrans.getReceivedProtocol(), rftrans.getReceivedBitlength(), rftrans.getReceivedDelay(), rftrans.getReceivedValue());

    if (rf_recv_slot != -1) {
      // Write to memory and store in EEPROM.
      store_rf_data(rf_recv_slot, (uint8_t)rftrans.getReceivedProtocol(), (uint8_t)rftrans.getReceivedBitlength(),
                    (uint16_t)rftrans.getReceivedDelay(), rftrans.getReceivedValue());

      rf_recv_slot = -1;  // Reset
      RGB.control(false);
    }

    rftrans.resetAvailable();
  }
}