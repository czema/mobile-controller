#ifndef SLOT_H
#define SLOT_H

#include "Particle.h"

// Parses a slot number sent to a cloud function.  Returns the slot if `data` is a plain non-negative integer below
// `max`, otherwise -1.  (`atoi` would silently turn empty or non-numeric input into slot 0.)
inline int parse_slot(const String &data, int max) {
  if (data.length() == 0 || data.length() > 5) return -1;
  for (unsigned int i = 0; i < data.length(); i++) {
    if (!isdigit((unsigned char)data.charAt(i))) return -1;
  }

  int slot = data.toInt();
  return slot < max ? slot : -1;
}

#endif  // SLOT_H
