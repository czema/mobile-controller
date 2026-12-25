#include "ir.h"
#include "slot.h"
#include <IRremote.h>

IRsend irsend;  // Hard coded to send on pin A5.
IRrecv irrecv(IR_RECV_PIN);

decode_results results;
int ir_recv_slot = -1;  // The current slot to store an IR value in.

void store_ir_data(int slot, uint8_t type, uint8_t bits, uint32_t value) {
  // Write to EEPROM.
  IRdata ir = {type, bits, value};

  int addr = IR_EEPROM_ADDR + (sizeof(IRdata) * slot);
  EEPROM.put(addr, ir);  // Store
  Log.info("Stored IR data at %d (size %d * idx %d).", addr, sizeof(IRdata), slot);
}

int func_ir_dump(String data) {
  IRdata irdata[IR_MAX_DATA];
  EEPROM.get(IR_EEPROM_ADDR, irdata);
  Log.info("%d bytes", sizeof(irdata));
  Log.dump(LogLevel::INFO_LEVEL, &irdata, sizeof(irdata));
  Log.printf(LogLevel::INFO_LEVEL, "\r\n");

  return 1;
}

int func_ir_erase(String data) {
  // Erase the IR data in this slot.
  int slot = parse_slot(data, 256);
  if (slot == 255) {
    // Special code that means "erase all".
    EEPROM.clear();

    Log.warn("Cleared EEPROM.");

    return 2;
  } else if (slot < 0 || slot >= IR_MAX_DATA) {
    Log.error("func_ir_erase - Invalid slot \"%s\", expecting 0-%d.", data.c_str(), IR_MAX_DATA - 1);
    return -1;
  }

  Log.warn("func_ir_erase - Clearing slot %d.", slot);
  store_ir_data(slot, -1, -1, -1);

  return 1;
}

int func_ir_recv(String data) {
  // Store the slot number and activate the IR receiver.
  // The call to `decode` in `loop` will return true if a signal is received.
  // Store the type, value, and bits in memory at this slot.

  int slot = parse_slot(data, IR_MAX_DATA);
  if (slot < 0) {
    Log.error("func_ir_recv - Invalid slot \"%s\", expecting 0-%d.", data.c_str(), IR_MAX_DATA - 1);
    return -1;
  }

  RGB.control(true);
  RGB.color(128, 0, 0);

  // Start watching for a signal.  This is non-blocking, calling `decode` will let you know if a signal was received.
  // Transmitting a signal will cause the system to stop waiting for an incoming signal.
  // This resets the receiver state, so it must happen before `ir_recv_slot` is set; otherwise `ir_loop` (which runs
  // on a different thread) could decode the previous, still-buffered signal into the new slot.
  irrecv.enableIRIn();
  irrecv.blink13(true);

  ir_recv_slot = slot;

  Log.info("Watching for an IR signal, will store in slot %d.", ir_recv_slot);

  return 1;
}

int func_ir_send(String data) {
  // Lookup the slot type/value/bits from memory.
  int slot = parse_slot(data, IR_MAX_DATA);
  if (slot < 0) {
    Log.error("func_ir_send - Invalid slot \"%s\", expecting 0-%d.", data.c_str(), IR_MAX_DATA - 1);
    return -1;
  }

  IRdata ir;
  int addr = IR_EEPROM_ADDR + (sizeof(IRdata) * slot);
  EEPROM.get(addr, ir);

  if (ir.type == 0xFF) {
    Log.warn("func_ir_send - Uninitialized slot.");
    return -2;
  }

  RGB.control(true);
  RGB.color(0, 255, 0);

  Log.info("func_ir_send - Sending type: %d, bits: %d, value: %lu", ir.type, ir.bits, ir.value);

  // Send immediately.
  int result = 1;
  switch (ir.type) {
    case NEC:
      irsend.sendNEC(ir.value, ir.bits);
      break;
    default:
      Log.warn("Unrecognized IR type %d. Expecting %d.", ir.type, NEC);
      result = -3;
      break;
  }

  if (ir_recv_slot != -1) {
    // Transmitting stops the receive timer.  If a recording was in progress, restart the receiver and put the
    // "recording" color back so it keeps waiting for a signal.
    irrecv.enableIRIn();
    RGB.color(128, 0, 0);
  } else {
    RGB.control(false);
  }

  return result;
}

void ir_setup() {}

void ir_loop() {
  if (ir_recv_slot != -1) {
    // If a function activated the IR receiver, start checking if a signal is received.
    // Store it in the designated slot.
    if (irrecv.decode(&results)) {
      Log.info("loop - IR received, type: %d, bits: %d, value: %lu", results.decode_type, results.bits, results.value);

      // Only NEC codes can be sent back out.  Ignore anything else (other protocols, or noise decoded as UNKNOWN) and
      // NEC repeat frames (sent while a button is held, they carry no button code), and keep waiting.
      if (results.decode_type != NEC || results.bits == 0 || results.value == REPEAT) {
        Log.info("loop - Ignoring IR signal that is not a NEC button code.");
        irrecv.resume();
        return;
      }

      // Write to memory and store in EEPROM.
      store_ir_data(ir_recv_slot, (uint8_t)results.decode_type, (uint8_t)results.bits, results.value);

      ir_recv_slot = -1;  // Reset
      irrecv.blink13(false);
      RGB.control(false);
    }
  }
}