#include <unity.h>
#include "acaia_protocol.h"

void setUp() {}
void tearDown() {}

void testWeightFrameMatchesRealLunarLayout() {
  const uint8_t expected[] = {0xEF, 0xDD, 0x0C, 0x0C, 0x05, 0xDF, 0x06, 0x00, 0x00, 0x01,
                              0x00, 0x07, 0x00, 0x00, 0x02, 0xF3, 0x0D};
  const AcaiaFrame frame = acaiaWeightFrame(1759, 2);
  TEST_ASSERT_EQUAL_size_t(sizeof(expected), frame.length);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, frame.bytes, sizeof(expected));
}

void testNegativeWeightSetsSignFlag() {
  const AcaiaFrame frame = acaiaWeightFrame(-25, 0);
  TEST_ASSERT_EQUAL_HEX8(25, frame.bytes[5]);
  TEST_ASSERT_EQUAL_HEX8(0x02, frame.bytes[10]);
}

void testGramsRoundToTenths() {
  TEST_ASSERT_EQUAL_INT32(183, acaiaTenthsOfGram(18.26f));
  TEST_ASSERT_EQUAL_INT32(-4, acaiaTenthsOfGram(-0.36f));
  TEST_ASSERT_EQUAL_INT32(0, acaiaTenthsOfGram(NAN));
}

void testStatusFrameReportsBatteryAndGrams() {
  const AcaiaFrame frame = acaiaStatusFrame(87);
  TEST_ASSERT_EQUAL_HEX8(ACAIA_MSG_STATUS, frame.bytes[2]);
  TEST_ASSERT_EQUAL_UINT8(87, frame.bytes[4]);
  TEST_ASSERT_EQUAL_UINT8(2, frame.bytes[5]);
  TEST_ASSERT_EQUAL_size_t(13, frame.length);
}

void testParsesConcatenatedClientCommands() {
  const uint8_t write[] = {
    0xEF, 0xDD, 0x0B, 0x30, 0x31, 0x32, 0x9A, 0x6D,
    0xEF, 0xDD, 0x0C, 0x09, 0x00, 0x01, 0x01, 0x02, 0x02, 0x05, 0x03, 0x04, 0x15, 0x06,
    0xEF, 0xDD, 0x04, 0x00, 0x00, 0x00,
    0xEF, 0xDD, 0x0D, 0x00, 0x00, 0x00, 0x00,
    0xEF, 0xDD, 0x0D, 0x00, 0x02, 0x00, 0x02,
    0xEF, 0xDD, 0x00, 0x02, 0x00, 0x02, 0x00,
  };
  AcaiaCommand commands[8];
  const size_t count = acaiaParseCommands(write, sizeof(write), commands, 8);
  TEST_ASSERT_EQUAL_size_t(6, count);
  TEST_ASSERT_EQUAL(ACAIA_CMD_IDENT, commands[0]);
  TEST_ASSERT_EQUAL(ACAIA_CMD_NOTIFICATION_REQUEST, commands[1]);
  TEST_ASSERT_EQUAL(ACAIA_CMD_TARE, commands[2]);
  TEST_ASSERT_EQUAL(ACAIA_CMD_TIMER_START, commands[3]);
  TEST_ASSERT_EQUAL(ACAIA_CMD_TIMER_STOP, commands[4]);
  TEST_ASSERT_EQUAL(ACAIA_CMD_HEARTBEAT, commands[5]);
}

void testIgnoresBytesWithoutHeader() {
  const uint8_t noise[] = {0x03, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x0C};
  AcaiaCommand commands[4];
  TEST_ASSERT_EQUAL_size_t(0, acaiaParseCommands(noise, sizeof(noise), commands, 4));
  TEST_ASSERT_FALSE(acaiaIsFrame(noise, sizeof(noise)));
}

void testCapsCommandCount() {
  const uint8_t tares[] = {0xEF, 0xDD, 0x04, 0x00, 0xEF, 0xDD, 0x04, 0x00, 0xEF, 0xDD, 0x04, 0x00};
  AcaiaCommand commands[2];
  TEST_ASSERT_EQUAL_size_t(2, acaiaParseCommands(tares, sizeof(tares), commands, 2));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(testWeightFrameMatchesRealLunarLayout);
  RUN_TEST(testNegativeWeightSetsSignFlag);
  RUN_TEST(testGramsRoundToTenths);
  RUN_TEST(testStatusFrameReportsBatteryAndGrams);
  RUN_TEST(testParsesConcatenatedClientCommands);
  RUN_TEST(testIgnoresBytesWithoutHeader);
  RUN_TEST(testCapsCommandCount);
  return UNITY_END();
}
