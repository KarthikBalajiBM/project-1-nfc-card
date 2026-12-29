// Write a website URL to an NFC tag: ESP32 + PN532 over I2C
// Wiring: GND->GND, VCC->3V3, SDA->D21, SCL->D22
// PN532 DIP switches (set with power OFF): 1 = ON, 2 = OFF
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PN532.h>

// ===== YOUR SITE, without "https://" =====
// MIFARE Classic tags allow max 38 characters.
const char MY_SITE[] = "<your site>" " ";
// =========================================

// IRQ and reset are NOT wired; 18/19 are just spare pins the library asks for
Adafruit_PN532 nfc(18, 19);
const uint8_t HTTPS_PREFIX = 0x04;  // NDEF code for "https://"

// NTAG213/215/216 (7-byte UID): works with iPhone and Android
bool writeNtag() {
  uint8_t buf[144] = {0};
  size_t len = strlen(MY_SITE);
  if (len + 8 > sizeof(buf)) return false;

  const uint8_t head[] = {0x03, uint8_t(len + 5), 0xD1, 0x01,
                          uint8_t(len + 1), 'U', HTTPS_PREFIX};
  memcpy(buf, head, sizeof(head));
  memcpy(buf + sizeof(head), MY_SITE, len);
  buf[sizeof(head) + len] = 0xFE;  // end marker

  for (size_t i = 0; i < len + 8; i += 4) {
    if (!nfc.ntag2xx_WritePage(4 + i / 4, buf + i)) return false;
  }
  return true;
}

// MIFARE Classic (4-byte UID): some Android phones only, never iPhone
bool writeClassic(uint8_t *uid, uint8_t uidLen) {
  uint8_t factoryKey[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t ndefKey[] = {0xD3, 0xF7, 0xD3, 0xF7, 0xD3, 0xF7};

  if (strlen(MY_SITE) > 38) {
    Serial.println("URL too long for this tag (max 38).");
    return false;
  }
  if (nfc.mifareclassic_AuthenticateBlock(uid, uidLen, 0, 0, factoryKey)) {
    // Fresh tag: convert it to NDEF format first
    if (!nfc.mifareclassic_FormatNDEF()) return false;
    if (!nfc.mifareclassic_AuthenticateBlock(uid, uidLen, 4, 0, factoryKey)) return false;
  } else {
    // Already formatted. A failed auth halts the tag, so select it again
    if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 1000)) return false;
    if (!nfc.mifareclassic_AuthenticateBlock(uid, uidLen, 4, 0, ndefKey)) return false;
  }
  return nfc.mifareclassic_WriteNDEFURI(1, HTTPS_PREFIX, MY_SITE);
}

void setup() {
  Serial.begin(115200);
  nfc.begin();
  if (!nfc.getFirmwareVersion()) {
    Serial.println("PN532 not found: check solder, wires, DIP switches.");
    while (true) delay(1000);
  }
  nfc.SAMConfig();
  Serial.println("Ready. Hold a tag on the PN532...");
}

void loop() {
  uint8_t uid[10] = {0};
  uint8_t uidLen = 0;
  if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen)) return;

  Serial.println(uidLen == 4 ? "Tag type: MIFARE Classic" : "Tag type: NTAG/Ultralight");
  bool ok = (uidLen == 4) ? writeClassic(uid, uidLen) : writeNtag();
  Serial.println(ok ? "Written! Now tap it with your phone." : "Failed. Hold it still and retry.");
  delay(3000);
}
