#ifndef ACAIA_PROTOCOL_H
#define ACAIA_PROTOCOL_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

const uint8_t ACAIA_HEADER1 = 0xEF;
const uint8_t ACAIA_HEADER2 = 0xDD;
const size_t ACAIA_MAX_FRAME_LENGTH = 32;

enum AcaiaMessageType : uint8_t {
  ACAIA_MSG_HEARTBEAT = 0x00,
  ACAIA_MSG_TARE = 0x04,
  ACAIA_MSG_GET_SETTINGS = 0x06,
  ACAIA_MSG_STATUS = 0x08,
  ACAIA_MSG_IDENT = 0x0B,
  ACAIA_MSG_EVENT = 0x0C,
  ACAIA_MSG_TIMER = 0x0D,
};

enum AcaiaEventType : uint8_t {
  ACAIA_EVENT_WEIGHT = 0x05,
  ACAIA_EVENT_TIMER = 0x07,
};

enum AcaiaCommand : uint8_t {
  ACAIA_CMD_UNKNOWN,
  ACAIA_CMD_HEARTBEAT,
  ACAIA_CMD_IDENT,
  ACAIA_CMD_NOTIFICATION_REQUEST,
  ACAIA_CMD_GET_SETTINGS,
  ACAIA_CMD_TARE,
  ACAIA_CMD_TIMER_START,
  ACAIA_CMD_TIMER_STOP,
  ACAIA_CMD_TIMER_RESET,
};

struct AcaiaFrame {
  uint8_t bytes[ACAIA_MAX_FRAME_LENGTH];
  size_t length;
};

static inline AcaiaFrame acaiaEncode(uint8_t type, const uint8_t *payload, size_t payloadLength) {
  AcaiaFrame frame = {};
  frame.bytes[0] = ACAIA_HEADER1;
  frame.bytes[1] = ACAIA_HEADER2;
  frame.bytes[2] = type;
  frame.length = 3;
  uint8_t checksumEven = 0;
  uint8_t checksumOdd = 0;
  for (size_t i = 0; i < payloadLength && frame.length < ACAIA_MAX_FRAME_LENGTH - 2; i++) {
    frame.bytes[frame.length++] = payload[i];
    if (i % 2 == 0) {
      checksumEven = static_cast<uint8_t>(checksumEven + payload[i]);
    } else {
      checksumOdd = static_cast<uint8_t>(checksumOdd + payload[i]);
    }
  }
  frame.bytes[frame.length++] = checksumEven;
  frame.bytes[frame.length++] = checksumOdd;
  return frame;
}

static inline int32_t acaiaTenthsOfGram(float grams) {
  if (isnan(grams)) return 0;
  const float tenths = roundf(grams * 10.0f);
  if (tenths > 2000000.0f) return 2000000;
  if (tenths < -2000000.0f) return -2000000;
  return static_cast<int32_t>(tenths);
}

static inline AcaiaFrame acaiaWeightFrame(int32_t weightTenths, uint32_t timerTenths) {
  const uint32_t magnitude = static_cast<uint32_t>(weightTenths < 0 ? -weightTenths : weightTenths);
  const uint8_t payload[12] = {
    12,
    ACAIA_EVENT_WEIGHT,
    static_cast<uint8_t>(magnitude),
    static_cast<uint8_t>(magnitude >> 8),
    static_cast<uint8_t>(magnitude >> 16),
    static_cast<uint8_t>(magnitude >> 24),
    1,
    static_cast<uint8_t>(weightTenths < 0 ? 0x02 : 0x00),
    ACAIA_EVENT_TIMER,
    static_cast<uint8_t>(timerTenths / 600),
    static_cast<uint8_t>(timerTenths / 10 % 60),
    static_cast<uint8_t>(timerTenths % 10),
  };
  return acaiaEncode(ACAIA_MSG_EVENT, payload, sizeof(payload));
}

static inline AcaiaFrame acaiaStatusFrame(uint8_t batteryPercent) {
  const uint8_t payload[8] = {8, static_cast<uint8_t>(batteryPercent & 0x7F), 2, 0, 0, 0, 1, 0};
  return acaiaEncode(ACAIA_MSG_STATUS, payload, sizeof(payload));
}

static inline bool acaiaIsFrame(const uint8_t *data, size_t length) {
  return data != nullptr && length >= 2 && data[0] == ACAIA_HEADER1 && data[1] == ACAIA_HEADER2;
}

static inline bool acaiaHeaderAt(const uint8_t *data, size_t length, size_t index) {
  return index + 1 < length && data[index] == ACAIA_HEADER1 && data[index + 1] == ACAIA_HEADER2;
}

static inline AcaiaCommand acaiaTimerCommand(const uint8_t *payload, size_t payloadLength) {
  if (payloadLength < 2) return ACAIA_CMD_UNKNOWN;
  if (payload[1] == 0x00) return ACAIA_CMD_TIMER_START;
  if (payload[1] == 0x01) return ACAIA_CMD_TIMER_RESET;
  if (payload[1] == 0x02) return ACAIA_CMD_TIMER_STOP;
  return ACAIA_CMD_UNKNOWN;
}

static inline AcaiaCommand acaiaClassify(uint8_t type, const uint8_t *payload, size_t payloadLength) {
  switch (type) {
    case ACAIA_MSG_HEARTBEAT:
      return ACAIA_CMD_HEARTBEAT;
    case ACAIA_MSG_IDENT:
      return ACAIA_CMD_IDENT;
    case ACAIA_MSG_EVENT:
      return ACAIA_CMD_NOTIFICATION_REQUEST;
    case ACAIA_MSG_GET_SETTINGS:
      return ACAIA_CMD_GET_SETTINGS;
    case ACAIA_MSG_TARE:
      return ACAIA_CMD_TARE;
    case ACAIA_MSG_TIMER:
      return acaiaTimerCommand(payload, payloadLength);
    default:
      return ACAIA_CMD_UNKNOWN;
  }
}

static inline size_t acaiaParseCommands(const uint8_t *data, size_t length,
                                        AcaiaCommand *commands, size_t maxCommands) {
  if (data == nullptr || commands == nullptr) return 0;
  size_t count = 0;
  size_t index = 0;
  while (index + 2 < length && count < maxCommands) {
    if (!acaiaHeaderAt(data, length, index)) {
      index++;
      continue;
    }
    const size_t payloadStart = index + 3;
    size_t payloadEnd = payloadStart;
    while (payloadEnd < length && !acaiaHeaderAt(data, length, payloadEnd)) payloadEnd++;
    commands[count++] = acaiaClassify(data[index + 2], data + payloadStart, payloadEnd - payloadStart);
    index = payloadEnd;
  }
  return count;
}

static inline const char *acaiaCommandName(AcaiaCommand command) {
  switch (command) {
    case ACAIA_CMD_HEARTBEAT:
      return "heartbeat";
    case ACAIA_CMD_IDENT:
      return "ident";
    case ACAIA_CMD_NOTIFICATION_REQUEST:
      return "notification-request";
    case ACAIA_CMD_GET_SETTINGS:
      return "get-settings";
    case ACAIA_CMD_TARE:
      return "tare";
    case ACAIA_CMD_TIMER_START:
      return "timer-start";
    case ACAIA_CMD_TIMER_STOP:
      return "timer-stop";
    case ACAIA_CMD_TIMER_RESET:
      return "timer-reset";
    default:
      return "unknown";
  }
}

#endif
