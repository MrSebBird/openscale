#ifndef BLE_LUNAR_H
#define BLE_LUNAR_H

#include <esp_mac.h>
#include "acaia_protocol.h"

#define SUUID_ACAIA "49535343-fe7d-4ae5-8fa9-9fafd205e455"
#define CUUID_ACAIA_NOTIFY "49535343-1e4d-4bd9-ba61-23c647249616"
#define CUUID_ACAIA_WRITE "49535343-8841-43f4-a8d4-ecbe34729bb3"
#define CUUID_ACAIA_AUX "49535343-4c8a-39b3-2f49-511cff073b7e"

const size_t LUNAR_MAX_COMMANDS_PER_WRITE = 8;

static void bleNotifyReadPacket(uint8_t *data, size_t len);
static bool bleCanNotifyCurrent();

static void readBluetoothMac(uint8_t mac[6]) {
  esp_read_mac(mac, ESP_MAC_BT);
}

String lunarAdvertisedName() {
  uint8_t mac[6];
  readBluetoothMac(mac);
  char name[16];
  snprintf(name, sizeof(name), "LUNAR-%02X%02X%02X", mac[3], mac[4], mac[5]);
  return String(name);
}

void sendLunarFrame(AcaiaFrame frame) {
  if (!bleCanNotifyCurrent()) return;
  bleNotifyReadPacket(frame.bytes, frame.length);
}

void sendLunarWeight() {
  sendLunarFrame(acaiaWeightFrame(acaiaTenthsOfGram(f_displayedValue), 0));
}

void processLunarStatusResponse() {
  if (!b_lunarModeActive || !b_lunarStatusPending) return;
  if (!bleCanNotifyCurrent()) return;
  b_lunarStatusPending = false;
  sendLunarFrame(acaiaStatusFrame(static_cast<uint8_t>(batteryPercent())));
}

static void queueLunarStatusResponse() {
  b_lunarStatusPending = true;
#if HDS_ENABLE_ENERGY_MENU
  notifyEnergyMainLoop();
#endif
}

static void handleLunarCommand(AcaiaCommand command) {
  Serial.print("Lunar command: ");
  Serial.println(acaiaCommandName(command));
  switch (command) {
    case ACAIA_CMD_HEARTBEAT:
      t_heartBeat = millis();
      break;
    case ACAIA_CMD_IDENT:
    case ACAIA_CMD_NOTIFICATION_REQUEST:
    case ACAIA_CMD_GET_SETTINGS:
      t_heartBeat = millis();
      queueLunarStatusResponse();
      break;
    case ACAIA_CMD_TARE:
      requestRemoteTare();
      break;
    case ACAIA_CMD_TIMER_START:
      remoteReplacePending(WSP_TIMER_START, WSP_TIMER_STOP | WSP_TIMER_ZERO);
      break;
    case ACAIA_CMD_TIMER_STOP:
      remoteReplacePending(WSP_TIMER_STOP, WSP_TIMER_START | WSP_TIMER_ZERO);
      break;
    case ACAIA_CMD_TIMER_RESET:
      remoteReplacePending(WSP_TIMER_ZERO, WSP_TIMER_START | WSP_TIMER_STOP);
      break;
    default:
      break;
  }
}

static void printLunarWrite(const uint8_t *data, size_t len) {
  Serial.print("Lunar write HEX: ");
  for (size_t i = 0; i < len; i++) {
    if (data[i] < 0x10) Serial.print("0");
    Serial.print(data[i], HEX);
  }
  Serial.println();
}

class LunarWriteCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) {
    if (b_ota || characteristic == nullptr) return;
    const size_t len = characteristic->getLength();
    const uint8_t *data = characteristic->getData();
    if (data == nullptr || len == 0) return;
    printLunarWrite(data, len);
    AcaiaCommand commands[LUNAR_MAX_COMMANDS_PER_WRITE];
    const size_t count = acaiaParseCommands(data, len, commands, LUNAR_MAX_COMMANDS_PER_WRITE);
    for (size_t i = 0; i < count; i++) handleLunarCommand(commands[i]);
  }
};

static void addLunarInfoText(BLEService *service, uint16_t uuid, const char *text) {
  BLECharacteristic *characteristic =
    service->createCharacteristic(BLEUUID(uuid), BLECharacteristic::PROPERTY_READ);
  characteristic->setValue(String(text));
}

static void setupLunarDeviceInformation(BLEServer *server) {
  uint8_t mac[6];
  readBluetoothMac(mac);
  char serial[13];
  snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  uint8_t systemId[8] = {mac[5], mac[4], mac[3], 0xFE, 0xFF, mac[2], mac[1], mac[0]};

  BLEService *info = server->createService(BLEUUID(static_cast<uint16_t>(0x180A)));
  addLunarInfoText(info, 0x2A29, "acaia");
  addLunarInfoText(info, 0x2A24, "LUNAR");
  addLunarInfoText(info, 0x2A25, serial);
  addLunarInfoText(info, 0x2A27, "1.0");
  addLunarInfoText(info, 0x2A26, "1.0.016");
  addLunarInfoText(info, 0x2A28, "1.0.016");
  BLECharacteristic *systemIdCharacteristic =
    info->createCharacteristic(BLEUUID(static_cast<uint16_t>(0x2A23)), BLECharacteristic::PROPERTY_READ);
  systemIdCharacteristic->setValue(systemId, sizeof(systemId));
  info->start();
}

static void startLunarAdvertising(const String &name) {
  pAdvertising = BLEDevice::getAdvertising();
  BLEAdvertisementData advertisement;
  advertisement.setFlags(0x06);
  advertisement.setName(name);
  BLEAdvertisementData scanResponse;
  scanResponse.setCompleteServices(BLEUUID(SUUID_ACAIA));
  pAdvertising->setAdvertisementData(advertisement);
  pAdvertising->setScanResponseData(scanResponse);
  pAdvertising->start();
}

void lunarBleInit() {
  const String name = lunarAdvertisedName();
  BLEDevice::init(name);
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  pService = pServer->createService(BLEUUID(SUUID_ACAIA));
  pReadCharacteristic = pService->createCharacteristic(
    BLEUUID(CUUID_ACAIA_NOTIFY),
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  pReadCharacteristic->setCallbacks(new Fff4Callbacks());
  pWriteCharacteristic = pService->createCharacteristic(
    BLEUUID(CUUID_ACAIA_WRITE),
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  pWriteCharacteristic->setCallbacks(new LunarWriteCallbacks());
  BLECharacteristic *auxCharacteristic = pService->createCharacteristic(
    BLEUUID(CUUID_ACAIA_AUX),
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
      | BLECharacteristic::PROPERTY_NOTIFY);
  auxCharacteristic->setCallbacks(new LunarWriteCallbacks());
  pService->start();
  setupLunarDeviceInformation(pServer);
  startLunarAdvertising(name);
  Serial.print("Lunar mode: advertising as ");
  Serial.println(name);
}

#endif
