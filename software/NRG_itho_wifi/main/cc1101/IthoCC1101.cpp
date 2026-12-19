/*
   Author: Klusjesman, supersjimmie, modified and reworked by arjenhiemstra
*/

#include "IthoCC1101.h"
#include "IthoPacket.h"
#include "spider_protocol.h"
#include "legacy_protocol.h"
#include "rf_kwh_meter.h"
#include "sys_log.h" // Spider bind/TX logging
#include <string>

RFStatusCallback_t IthoCC1101::rf31DACallback = nullptr;
RFStatusCallback_t IthoCC1101::rf31D9Callback = nullptr;
RFStatusCallback_t IthoCC1101::rfKwhCallback = nullptr;
RFStatusCallback_t IthoCC1101::rf10D0Callback = nullptr;
#include <Arduino.h>
#include <SPI.h>

// #define CRC_FILTER

////original sync byte pattern
// #define STARTBYTE 6 //relevant data starts 6 bytes after the sync pattern bytes 170/171
// #define SYNC1 170
// #define SYNC0 171
// #define MDMCFG2 0x02 //16bit sync word / 16bit specific

// alternative sync byte pattern (filter much more non-itho messages out)
#define STARTBYTE 0 // relevant data starts 0 bytes after the sync pattern bytes 179/42/171/42
#define SYNC1 187   // byte11 = 179, byte13 = 171 with SYNC1 = 187, 179 and 171 differ only by 1 bit
#define SYNC0 42
#define MDMCFG2 0x03 // 32bit sync word / 30bit specific

// alternative sync byte pattern
// #define STARTBYTE 2 //relevant data starts 2 bytes after the sync pattern bytes 179/42
// #define SYNC1 179
// #define SYNC0 42
// #define MDMCFG2 0x02 //16bit sync word / 16bit specific

// alternative sync byte pattern
// #define STARTBYTE 1 //relevant data starts 1 byte after the sync pattern bytes 89/149/85/149
// #define SYNC1 93 //byte11 = 89, byte13 = 85 with SYNC1 = 94, 89 and 85 differ only by 1 bit and line up with the start bit
// #define SYNC0 149
// #define MDMCFG2 0x03 //32bit sync word / 30bit specific

//
// Header field (1 byte)
// The bits are used as follows <00TTAAPP> where

// TT specifies the type of the message
// TT
// 00 RQ
// 01  I
// 10  W
// 11 RP

// AA specifies which address fields are present
// AA
// 00 addr0 + addr1 + addr2
// 01 addr2
// 10 addr0 + addr2
// 11 addr0 + addr1

// PP which params are present PP
// 1x Param 0 is present
// x1 Param 1 is present
//

#define DEVICEID_MASK 0xC

#define MESSAGE_TYPE_RQ_MASK 0x0
#define MESSAGE_TYPE_I_MASK 0x1
#define MESSAGE_TYPE_W_MASK 0x2
#define MESSAGE_TYPE_RP_MASK 0x3

#define OPT0_MASK 0x2
#define OPT1_MASK 0x1

#define HEADER_REMOTE_CMD 0x16        // message type: I, addr2, param0
#define HEADER_REMOTE_1FC9 0x18       // message type: I,addr0+addr2
#define HEADER_RFT_BIDIRECTIONAL 0x1C // message type: I, addr0+addr1
#define HEADER_JOIN_REPLY 0x2C        // message type: W, addr0+addr1
#define HEADER_10E0 0x18              // message type: 1, addr0+addr2
#define HEADER_31D9 0x1A              // message type: I, addr0+addr2, param0
#define HEADER_31DA 0x18              // message type: I, addr0+addr2
#define HEADER_2E10 0x14              // message type: I, addr2
#define HEADER_RQ_BIDIRECTIONAL 0x0C  // message type: RQ, addr0+addr1
#define HEADER_RP_BIDIRECTIONAL 0x3C  // message type: RP, addr0+addr1

void IthoCC1101::setLowPowerMode(bool lowPower)
{
  lowPowerTx = lowPower;
}

void IthoCC1101::setTxPowerLevel(uint8_t power)
{
  txPowerLevel = power;
}

// default constructor
IthoCC1101::IthoCC1101() : CC1101()
{

  sendTries = 3;

  cc_freq[0] = 0x6A;
  cc_freq[1] = 0x65;
  cc_freq[2] = 0x21;

  // ithoRF.device[0].sourceID[0] = defaultID[0];
  // ithoRF.device[0].sourceID[1] = defaultID[1];
  // ithoRF.device[0].sourceID[2] = defaultID[2];

  bindAllowed = false;
  allowAll = true;

} // IthoCC1101

// default destructor
IthoCC1101::~IthoCC1101()
{
} //~IthoCC1101

//                                  { IthoUnknown,  IthoJoin, IthoLeave,  IthoAway, IthoLow, IthoMedium,  IthoHigh,  IthoFull, IthoTimer1,  IthoTimer2,  IthoTimer3,  IthoAuto,  IthoAutoNight, IthoCook30,  IthoCook60, IthoTimerUser, IthoJoinReply, IthoPIRmotionOn, IthoPIRmotionOff }
const uint8_t *RFTCVE_Remote_Map[] = {nullptr, ithoMessageCVERFTJoinCommandBytes, ithoMessageLeaveCommandBytes, ithoMessageAwayCommandBytes, ithoMessageLowCommandBytes, ithoMessageMediumCommandBytes, ithoMessageHighCommandBytes, nullptr, ithoMessageTimer1CommandBytes, ithoMessageTimer2CommandBytes, ithoMessageTimer3CommandBytes, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
const uint8_t *RFTAUTO_Remote_Map[] = {nullptr, ithoMessageAUTORFTJoinCommandBytes, ithoMessageAUTORFTLeaveCommandBytes, ithoMessageAUTORFTAwayCommandBytes, ithoMessageAUTORFTLowCommandBytes, nullptr, ithoMessageAUTORFTHighCommandBytes, nullptr, ithoMessageAUTORFTTimer1CommandBytes, ithoMessageAUTORFTTimer2CommandBytes, ithoMessageAUTORFTTimer3CommandBytes, ithoMessageAUTORFTAutoCommandBytes, ithoMessageAUTORFTAutoNightCommandBytes, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
const uint8_t *RFTN_Remote_Map[] = {nullptr, ithoMessageAUTORFTNJoinCommandBytes, ithoMessageAUTORFTLeaveCommandBytes, ithoMessageAwayCommandBytes, ithoMessageLowCommandBytes, ithoMessageMediumCommandBytes, ithoMessageHighCommandBytes, nullptr, ithoMessageTimer1CommandBytes, ithoMessageTimer2CommandBytes, ithoMessageTimer3CommandBytes, nullptr, nullptr, nullptr, nullptr, nullptr, ithoMessageJoinReplyCommandBytes, nullptr, nullptr};
const uint8_t *RFTAUTON_Remote_Map[] = {nullptr, ithoMessageAUTORFTNJoinCommandBytes, ithoMessageAUTORFTLeaveCommandBytes, ithoMessageAwayCommandBytes, ithoMessageLowCommandBytes, ithoMessageMediumCommandBytes, ithoMessageHighCommandBytes, nullptr, ithoMessageTimer1CommandBytes, ithoMessageTimer2CommandBytes, ithoMessageTimer3CommandBytes, ithoMessageRV_CO2AutoCommandBytes, ithoMessageRV_CO2AutoNightCommandBytes, nullptr, nullptr, nullptr, ithoMessageJoinReplyCommandBytes, nullptr, nullptr};
const uint8_t *DEMANDFLOW_Remote_Map[] = {nullptr, ithoMessageDFJoinCommandBytes, ithoMessageLeaveCommandBytes, nullptr, ithoMessageDFLowCommandBytes, nullptr, ithoMessageDFHighCommandBytes, nullptr, ithoMessageDFTimer1CommandBytes, ithoMessageDFTimer2CommandBytes, ithoMessageDFTimer3CommandBytes, nullptr, nullptr, ithoMessageDFCook30CommandBytes, ithoMessageDFCook60CommandBytes, nullptr, nullptr, nullptr, nullptr};
const uint8_t *RFTRV_Remote_Map[] = {nullptr, ithoMessageRVJoinCommandBytes, ithoMessageLeaveCommandBytes, nullptr, ithoMessageLowCommandBytes, ithoMessageRV_CO2MediumCommandBytes, ithoMessageHighCommandBytes, nullptr, ithoMessageRV_CO2Timer1CommandBytes, ithoMessageRV_CO2Timer2CommandBytes, ithoMessageRV_CO2Timer3CommandBytes, ithoMessageRV_CO2AutoCommandBytes, ithoMessageRV_CO2AutoNightCommandBytes, nullptr, nullptr, nullptr, ithoMessageJoinReplyCommandBytes, nullptr, nullptr};
const uint8_t *RFTCO2_Remote_Map[] = {nullptr, ithoMessageCO2JoinCommandBytes, ithoMessageLeaveCommandBytes, nullptr, ithoMessageLowCommandBytes, ithoMessageRV_CO2MediumCommandBytes, ithoMessageHighCommandBytes, nullptr, ithoMessageRV_CO2Timer1CommandBytes, ithoMessageRV_CO2Timer2CommandBytes, ithoMessageRV_CO2Timer3CommandBytes, ithoMessageRV_CO2AutoCommandBytes, ithoMessageRV_CO2AutoNightCommandBytes, nullptr, nullptr, nullptr, ithoMessageJoinReplyCommandBytes, nullptr, nullptr};
const uint8_t *RFTPIR_Remote_Map[] = {nullptr, ithoMessagePIRJoinCommandBytes, ithoMessageLeaveCommandBytes, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, ithoMessageRFTPIRonCommandBytes, ithoMessageRFTPIRoffCommandBytes};
const uint8_t *RFTSpider_Remote_Map[] = {nullptr, ithoMessageSpiderJoinCommandBytes, ithoMessageLeaveCommandBytes, nullptr, ithoMessageSpiderLowCommandBytes, ithoMessageRV_CO2MediumCommandBytes, ithoMessageSpiderHighCommandBytes, nullptr, ithoMessageRV_CO2Timer1CommandBytes, ithoMessageRV_CO2Timer2CommandBytes, ithoMessageRV_CO2Timer3CommandBytes, ithoMessageRV_CO2AutoCommandBytes, ithoMessageRV_CO2AutoNightCommandBytes, nullptr, nullptr, nullptr, ithoMessageJoinReplyCommandBytes, nullptr, nullptr}; // auto night might be wrong

//                                         { IthoUnknown, IthoJoin, IthoLeave, IthoAway, IthoLow, IthoMedium, IthoHigh, IthoFull, IthoTimer1, IthoTimer2, IthoTimer3, IthoAuto, IthoAutoNight, IthoCook30, IthoCook60, IthoTimerUser, IthoJoinReply, IthoPIRmotionOn, IthoPIRmotionOff }
const uint8_t *ORCON15LF01_Remote_Map[] = {nullptr, orconMessageJoinCommandBytes, ithoMessageLeaveCommandBytes, orconMessageAwayCommandBytes, orconMessageButton1CommandBytes, orconMessageButton2CommandBytes, orconMessageButton3CommandBytes, nullptr, orconMessageTimer1CommandBytes, orconMessageTimer2CommandBytes, orconMessageTimer3CommandBytes, orconMessageAutoCommandBytes, nullptr, nullptr, nullptr, nullptr, orconMessageJoinReplyCommandBytes, nullptr, nullptr};

// 22F1 fan-mode buttons use scheme 04 (this MVS/VMC-15 family only accepts scheme 04;
// scheme 07 is ignored). The CO2-sensor join + 31E0 demand are independent of this.
const uint8_t *ORCONCO2_Remote_Map[] = {nullptr, orconCO2MessageJoinCommandBytes, ithoMessageLeaveCommandBytes, orconCO2MessageAwayCommandBytes, orconCO2MessageButton1CommandBytes, orconCO2MessageButton2CommandBytes, orconCO2MessageButton3CommandBytes, nullptr, orconCO2MessageTimer1CommandBytes, orconCO2MessageTimer2CommandBytes, orconCO2MessageTimer3CommandBytes, orconMessageAutoCommandBytes, nullptr, nullptr, nullptr, nullptr, orconMessageJoinReplyCommandBytes, nullptr, nullptr};

struct ihtoRemoteCmdMap
{
  RemoteTypes type;
  const uint8_t **commandMapping;
};

const struct ihtoRemoteCmdMap ihtoRemoteCmdMapping[]{
    {RFTCVE, RFTCVE_Remote_Map},
    {RFTAUTO, RFTAUTO_Remote_Map},
    {RFTN, RFTN_Remote_Map},
    {RFTAUTON, RFTAUTON_Remote_Map},
    {DEMANDFLOW, DEMANDFLOW_Remote_Map},
    {RFTRV, RFTRV_Remote_Map},
    {RFTCO2, RFTCO2_Remote_Map},
    {RFTPIR, RFTPIR_Remote_Map},
    {RFTSPIDER, RFTSpider_Remote_Map},
    {ORCON15LF01, ORCON15LF01_Remote_Map},
    {ORCONCO2, ORCONCO2_Remote_Map}};

void IthoCC1101::initSendMessage(uint8_t len)
{
  // finishTransfer();
  writeCommand(CC1101_SIDLE);
  delayMicroseconds(1);
  writeRegister(CC1101_IOCFG0, 0x2E);
  delayMicroseconds(1);
  writeRegister(CC1101_IOCFG1, 0x2E);
  delayMicroseconds(1);
  writeCommand(CC1101_SIDLE);
  writeCommand(CC1101_SPWD);
  delayMicroseconds(2);

  /*
    Configuration reverse engineered from remote print. The commands below are used by IthoDaalderop.
    Base frequency    868.299866MHz
    Channel       0
    Channel spacing   199.951172kHz
    Carrier frequency 868.299866MHz
    Xtal frequency    26.000000MHz
    Data rate     38.3835kBaud
    Manchester      disabled
    Modulation      2-FSK
    Deviation     50.781250kHz
    TX power      ?
    PA ramping      enabled
    Whitening     disabled
  */
  writeCommand(CC1101_SRES);
  delayMicroseconds(1);
  writeRegister(CC1101_IOCFG0, 0x2E);      // High impedance (3-state)
  writeRegister(CC1101_FREQ2, cc_freq[2]); // 00100001  878MHz-927.8MHz
  writeRegister(CC1101_FREQ1, cc_freq[1]); // 01100101
  writeRegister(CC1101_FREQ0, cc_freq[0]); // 01101010
  writeRegister(CC1101_MDMCFG4, 0x5A);     // difference compared to message1
  writeRegister(CC1101_MDMCFG3, 0x83);     // difference compared to message1
  writeRegister(CC1101_MDMCFG2, 0x00);     // 00000000  2-FSK, no manchester encoding/decoding, no preamble/sync
  writeRegister(CC1101_MDMCFG1, 0x22);     // 00100010
  writeRegister(CC1101_MDMCFG0, 0xF8);     // 11111000
  writeRegister(CC1101_CHANNR, 0x00);      // 00000000
  writeRegister(CC1101_DEVIATN, 0x50);     // difference compared to message1
  writeRegister(CC1101_FREND0, 0x17);      // 00010111  use index 7 in PA table
  writeRegister(CC1101_MCSM0, 0x18);       // 00011000  PO timeout Approx. 146microseconds - 171microseconds, Auto calibrate When going from IDLE to RX or TX (or FSTXON)
  writeRegister(CC1101_FSCAL3, 0xA9);      // 10101001
  writeRegister(CC1101_FSCAL2, 0x2A);      // 00101010
  writeRegister(CC1101_FSCAL1, 0x00);      // 00000000
  writeRegister(CC1101_FSCAL0, 0x11);      // 00010001
  writeRegister(CC1101_FSTEST, 0x59);      // 01011001  For test only. Do not write to this register.
  writeRegister(CC1101_TEST2, 0x81);       // 10000001  For test only. Do not write to this register.
  writeRegister(CC1101_TEST1, 0x35);       // 00110101  For test only. Do not write to this register.
  writeRegister(CC1101_TEST0, 0x0B);       // 00001011  For test only. Do not write to this register.
  writeRegister(CC1101_PKTCTRL0, 0x12);    // 00010010  Enable infinite length packets, CRC disabled, Turn data whitening off, Serial Synchronous mode
  writeRegister(CC1101_ADDR, 0x00);        // 00000000
  writeRegister(CC1101_PKTLEN, 0xFF);      // 11111111  //Not used, no hardware packet handling

  // PA table: use per-remote TX power level (byte 7 of PA table)
  uint8_t paTable[8];
  memcpy(paTable, ithoPaTableSend, 8);
  paTable[7] = txPowerLevel;
  writeBurstRegister(CC1101_PATABLE | CC1101_WRITE_BURST, paTable, 8);

  // difference, message1 sends a STX here
  writeCommand(CC1101_SIDLE);
  writeCommand(CC1101_SIDLE);

  writeRegister(CC1101_MDMCFG4, 0x5A); // difference compared to message1
  writeRegister(CC1101_MDMCFG3, 0x83); // difference compared to message1
  writeRegister(CC1101_DEVIATN, 0x50); // difference compared to message1
  writeRegister(CC1101_IOCFG0, 0x2D);  // GDO0_Z_EN_N. When this output is 0, GDO0 is configured as input (for serial TX data).
  writeRegister(CC1101_IOCFG1, 0x0B);  // Serial Clock. Synchronous to the data in synchronous serial mode.

  writeCommand(CC1101_STX);
  writeCommand(CC1101_SIDLE);

  writeRegister(CC1101_MDMCFG4, 0x5A); // difference compared to message1
  writeRegister(CC1101_MDMCFG3, 0x83); // difference compared to message1
  writeRegister(CC1101_DEVIATN, 0x50); // difference compared to message1
  // writeRegister(CC1101_IOCFG0 ,0x2D);   //GDO0_Z_EN_N. When this output is 0, GDO0 is configured as input (for serial TX data).
  // writeRegister(CC1101_IOCFG1 ,0x0B);   //Serial Clock. Synchronous to the data in synchronous serial mode.

  // Itho is using serial mode for transmit. We want to use the TX FIFO with fixed packet length for simplicity.
  writeRegister(CC1101_IOCFG0, 0x2E);
  writeRegister(CC1101_IOCFG1, 0x2E);
  writeRegister(CC1101_PKTCTRL0, 0x00);
  writeRegister(CC1101_PKTCTRL1, 0x00);

  writeRegister(CC1101_PKTLEN, len);
}

void IthoCC1101::finishTransfer()
{
  writeCommand(CC1101_SIDLE);
  delayMicroseconds(1);

  writeRegister(CC1101_IOCFG0, 0x2E);
  writeRegister(CC1101_IOCFG1, 0x2E);

  writeCommand(CC1101_SIDLE);
  writeCommand(CC1101_SPWD);
}

void IthoCC1101::initReceive()
{
  /*
    Configuration reverse engineered from RFT print.

    Base frequency    868.299866MHz
    Channel       0
    Channel spacing   199.951172kHz
    Carrier frequency 868.299866MHz
    Xtal frequency    26.000000MHz
    Data rate     38.3835kBaud
    RX filter BW    325.000000kHz
    Manchester      disabled
    Modulation      2-FSK
    Deviation     50.781250kHz
    TX power      0x6F,0x26,0x2E,0x7F,0x8A,0x84,0xCA,0xC4
    PA ramping      enabled
    Whitening     disabled
  */
  writeCommand(CC1101_SRES);

  writeRegister(CC1101_TEST0, 0x09);
  writeRegister(CC1101_FSCAL2, 0x00);

  // 0x6F,0x26,0x2E,0x7F,0x8A,0x84,0xCA,0xC4
  writeBurstRegister(CC1101_PATABLE | CC1101_WRITE_BURST, ithoPaTableReceive, 8);

  writeCommand(CC1101_SCAL);

  // wait for calibration to finish (bounded: a chip that does not answer must not hang the task)
  waitMarcState(CC1101_MARCSTATE_IDLE, 0xFF, CAL_WAIT_MS);

  writeRegister(CC1101_FSCAL2, 0x00);
  writeRegister(CC1101_MCSM0, 0x18); // no auto calibrate
  writeRegister(CC1101_FREQ2, cc_freq[2]);
  writeRegister(CC1101_FREQ1, cc_freq[1]);
  writeRegister(CC1101_FREQ0, cc_freq[0]);
  writeRegister(CC1101_IOCFG0, 0x2E);  // High impedance (3-state)
  writeRegister(CC1101_IOCFG2, 0x06);  // 0x06 Assert when sync word has been sent / received, and de-asserts at the end of the packet.
  writeRegister(CC1101_FSCTRL1, 0x0F); // change 06
  writeRegister(CC1101_FSCTRL0, 0x00);
  writeRegister(CC1101_MDMCFG4, 0x6A);
  writeRegister(CC1101_MDMCFG3, 0x83);
  writeRegister(CC1101_MDMCFG2, 0x10); // Enable digital DC blocking filter before demodulator, 2-FSK, Disable Manchester encoding/decoding, No preamble/sync
  writeRegister(CC1101_MDMCFG1, 0x22); // Disable FEC
  writeRegister(CC1101_MDMCFG0, 0xF8);
  writeRegister(CC1101_CHANNR, 0x00);
  writeRegister(CC1101_DEVIATN, 0x50);
  writeRegister(CC1101_FREND1, 0x56);
  writeRegister(CC1101_FREND0, 0x10);
  writeRegister(CC1101_MCSM0, 0x18); // no auto calibrate
  writeRegister(CC1101_FOCCFG, 0x16);
  writeRegister(CC1101_BSCFG, 0x6C);
  writeRegister(CC1101_AGCCTRL2, 0x43);
  writeRegister(CC1101_AGCCTRL1, 0x40);
  writeRegister(CC1101_AGCCTRL0, 0x91);
  writeRegister(CC1101_FSCAL3, 0xE9);
  writeRegister(CC1101_FSCAL2, 0x21);
  writeRegister(CC1101_FSCAL1, 0x00);
  writeRegister(CC1101_FSCAL0, 0x1F);
  writeRegister(CC1101_FSTEST, 0x59);
  writeRegister(CC1101_TEST2, 0x81);
  writeRegister(CC1101_TEST1, 0x35);
  writeRegister(CC1101_TEST0, 0x09);
  writeRegister(CC1101_PKTCTRL1, 0x04); // No address check, Append two bytes with status RSSI/LQI/CRC OK,
  writeRegister(CC1101_PKTCTRL0, 0x32); // Infinite packet length mode, CRC disabled for TX and RX, No data whitening, Asynchronous serial mode, Data in on GDO0 and data out on either of the GDOx pins
  writeRegister(CC1101_ADDR, 0x00);
  writeRegister(CC1101_PKTLEN, 0xFF);

  writeCommand(CC1101_SCAL);

  // wait for calibration to finish
  waitMarcState(CC1101_MARCSTATE_IDLE, 0xFF, CAL_WAIT_MS);

  writeRegister(CC1101_MCSM0, 0x18); // no auto calibrate

  writeCommand(CC1101_SIDLE);
  writeCommand(CC1101_SIDLE);

  writeRegister(CC1101_MDMCFG2, 0x00); // Enable digital DC blocking filter before demodulator, 2-FSK, Disable Manchester encoding/decoding, No preamble/sync
  writeRegister(CC1101_IOCFG0, 0x0D);  // Serial Data Output. Used for asynchronous serial mode.

  writeCommand(CC1101_SRX);

  waitMarcState(CC1101_MARCSTATE_RX, 0xFF, CAL_WAIT_MS);

  if (legacyRx)
    initReceiveLegacy();
  else
    initReceiveMessage();
}

// Pre-RAMSES Itho RF ("message1"): 8 kbaud chips, 25.4 kHz deviation, frame starts 170,170,170,173
void IthoCC1101::setLegacyModem()
{
  writeRegister(CC1101_MDMCFG4, 0x68); // 8.0 kbaud, 270 kHz RX bandwidth (812 kHz drowns in noise)
  writeRegister(CC1101_MDMCFG3, 0x43);
  writeRegister(CC1101_DEVIATN, 0x40); // 25.4 kHz
}

void IthoCC1101::initReceiveLegacy()
{
  writeCommand(CC1101_SIDLE);
  setLegacyModem();
  // loose: sync on 170,170 of the preamble and keep more bytes, for remotes with another sync or header
  const bool loose = legacyRx == 2;
  writeRegister(CC1101_PKTLEN, loose ? LEGACY_RX_LEN_LOOSE : LEGACY_RX_LEN); // the bytes after the sync
  writeRegister(CC1101_PKTCTRL0, 0x00);                                       // fixed length
  writeRegister(CC1101_PKTCTRL1, 0x00);
  writeRegister(CC1101_SYNC1, 170);
  writeRegister(CC1101_SYNC0, loose ? 170 : 173);
  writeRegister(CC1101_MDMCFG2, 0x02); // 2-FSK, 16/16 sync bits
  writeCommand(CC1101_SFRX);
  writeCommand(CC1101_SRX);
}

void IthoCC1101::sendLegacyRaw(const uint8_t *first, const uint8_t *rest, uint8_t len, uint8_t repeats)
{
  CC1101Packet packet;
  packet.length = len;
  for (uint8_t i = 0; i < repeats; i++)
  {
    memcpy(packet.data, i == 0 ? first : rest, len);
    initSendMessage(len);
    writeCommand(CC1101_SIDLE);
    setLegacyModem();
    sendData(&packet);
    finishTransfer();
    if (i < repeats - 1)
      delay(55); // gap between repeats of a real remote
  }
  initReceive();
}

bool IthoCC1101::sendLegacyCommand(uint8_t remote_index, const uint8_t sourceId[3], IthoCommand command)
{
  uint16_t cmd;
  switch (command)
  {
  case IthoLow:
    cmd = legacy::CMD_LOW;
    break;
  case IthoMedium:
    cmd = legacy::CMD_MEDIUM;
    break;
  case IthoHigh:
    cmd = legacy::CMD_HIGH;
    break;
  case IthoTimer1:
    cmd = legacy::CMD_TIMER1;
    break;
  case IthoTimer2:
    cmd = legacy::CMD_TIMER2;
    break;
  case IthoTimer3:
    cmd = legacy::CMD_TIMER3;
    break;
  case IthoJoin:
    cmd = legacy::CMD_JOIN;
    break;
  case IthoLeave:
    cmd = legacy::CMD_LEAVE;
    break;
  default:
    return false; // the old protocol has no away, auto or cook
  }
  // the protocol has 15 ID bits: fold the 3-byte remote ID into them
  const uint32_t v = (sourceId[0] << 16) | (sourceId[1] << 8) | sourceId[2];
  uint16_t id = (v ^ (v >> 15)) & 0x7FFF;
  const uint8_t *src = ithoRF.device[remote_index].sourceID;
  if (src[0] == 0 && src[1] == 0 && src[2] == 0)
    id ^= remote_index << 10; // module ID: keep slots apart

  const bool variant2 = ithoRF.device[remote_index].remType == RemoteTypes::RFLEGACY2;
  uint8_t first[legacy::FRAME_LEN];
  uint8_t rest[legacy::FRAME_LEN];
  legacy::buildFrame(id, cmd, ithoRF.device[remote_index].legacyPrev, first, variant2);
  legacy::buildFrame(id, cmd, legacy::prevCode(cmd), rest, variant2);
  sendLegacyRaw(first, rest, legacy::FRAME_LEN, legacy::REPEATS);
  ithoRF.device[remote_index].legacyPrev = legacy::prevCode(cmd);
  memcpy(legacyTxFrame, first, sizeof(legacyTxFrame));
  legacyTxRemote = remote_index;
  legacyTxPending = true;
  return true;
}

void IthoCC1101::initReceiveMessage()
{
  uint8_t marcState;

  writeCommand(CC1101_SIDLE); // idle

  // set datarate
  writeRegister(CC1101_MDMCFG4, 0x6A); // set kBaud
  writeRegister(CC1101_MDMCFG3, 0x83); // set kBaud
  writeRegister(CC1101_DEVIATN, 0x50);

  // set fifo mode with fixed packet length and sync bytes
  // writeRegister(CC1101_PKTLEN , 63);      //63 bytes message (sync at beginning of message is removed by CC1101)

  // set fifo mode with fixed packet length and sync bytes
  writeRegister(CC1101_PKTCTRL0, 0x02);
  writeRegister(CC1101_SYNC1, SYNC1);
  writeRegister(CC1101_SYNC0, SYNC0);
  writeRegister(CC1101_MDMCFG2, MDMCFG2);
  writeRegister(CC1101_PKTCTRL1, 0x00);

  writeCommand(CC1101_SRX); // switch to RX state

  // Check that the RX state has been entered. This ran after every packet and every send as an unbounded loop:
  // a chip that stopped answering hung TaskCC1101 for good (CC1101 Task timed out, RF dead). Now two bounded tries.
  for (uint8_t attempt = 0; attempt < 2; attempt++)
  {
    marcState = waitMarcState(CC1101_MARCSTATE_RX, CC1101_MARCSTATE_RXFIFO_OVERFLOW, RX_WAIT_MS);
    if (marcState == CC1101_MARCSTATE_RX)
      return;
    writeCommand(CC1101_SIDLE);
    writeCommand(CC1101_SFRX); // also the way out of RXFIFO_OVERFLOW
    writeCommand(CC1101_SRX);
  }
  rxArmFailed = true; // the task's periodic RX check retries and logs
}

bool IthoCC1101::receivePacket()
{
  // Runs in task context (TaskCC1101), triggered by the RF ISR's notification —
  // the FIFO read used to run inside the ISR (up to ~34 ms). The caller is
  // responsible for serializing radio access against concurrent sends.
  if (legacyRx)
  {
    legacyRssi = readRegisterWithSyncProblem(CC1101_RSSI, CC1101_STATUS_REGISTER);
    readData(&legacyIn, legacyRx == 2 ? LEGACY_RX_LEN_LOOSE : LEGACY_RX_LEN); // leaves the radio in RX with the legacy settings
    legacyReady = true;
    return false;
  }
  // The RF interrupt fires on sync-word detect and the packet takes ~34 ms on air, so the status registers read
  // here still describe the packet being received (diagnostics only).
  CC1101Packet *pkt = &inMessage[inMessageIdx];
  pkt->rssi = readRegisterWithSyncProblem(CC1101_RSSI, CC1101_STATUS_REGISTER);
  pkt->lqi = readRegisterWithSyncProblem(CC1101_LQI, CC1101_STATUS_REGISTER);
  pkt->freqest = readRegisterWithSyncProblem(CC1101_FREQEST, CC1101_STATUS_REGISTER);
  readData(pkt, MAX_RAW);
  initReceiveMessage();
  inMessageIdx = 1 - inMessageIdx; // swap buffer so the next receive uses the other one

  return true;
}

void IthoCC1101::decodeBufferedPacket()
{
  // decode from the buffer the ISR is NOT currently writing to
  CC1101Packet *pkt = &inMessage[1 - inMessageIdx];
  lastRssi = pkt->rssi;
  lastLqi = pkt->lqi;
  lastFreqest = pkt->freqest;
  messageDecode(pkt, &inPacket);
}

IthoPacket *IthoCC1101::checkForNewPacket()
{
  return &inPacket;
}

bool IthoCC1101::parseMessage(IthoPacket *packetPtr)
{

  packetPtr->header = 0;
  packetPtr->deviceId0 = 0;
  packetPtr->deviceId1 = 0;
  packetPtr->deviceId2 = 0;
  packetPtr->param0 = 0;
  packetPtr->param1 = 0;
  packetPtr->opcode = 0;
  packetPtr->len = 0;
  packetPtr->error = 0;
  packetPtr->payloadPos = 0;

  uint8_t dataPos = 0;
  packetPtr->error = 0;
  packetPtr->remType = RemoteTypes::UNSETTYPE;
  packetPtr->command = IthoUnknown;
  packetPtr->spiderHeatingJoin = false;

  // first byte is the header of the message, this determines the structure of the rest of the message
  // The bits are used as follows <00TTAAPP>
  //  00 - Unused
  //  TT - Message type
  //  AA - Present DeviceID fields
  //  PP - Present Params
  packetPtr->header = packetPtr->dataDecoded[0];
  dataPos++;

  // packet type: RQ-Request:00, I-Inform:01, W-Write:10, RP-Response:11
  if ((packetPtr->dataDecoded[0] >> 4) > 3)
  {
    packetPtr->error = 1;
    return false;
  }

  packetPtr->deviceId0 = 0;
  packetPtr->deviceId1 = 0;
  packetPtr->deviceId2 = 0;

  // get DeviceID fields
  uint8_t idfield = (packetPtr->dataDecoded[0] >> 2) & 0x03;

  if (idfield == 0x00 || idfield == 0x02 || idfield == 0x03)
  {
    packetPtr->deviceId0 = packetPtr->dataDecoded[dataPos] << 16 | packetPtr->dataDecoded[dataPos + 1] << 8 | packetPtr->dataDecoded[dataPos + 2];
    dataPos += 3;
    if (idfield == 0x00 || idfield == 0x03)
    {
      packetPtr->deviceId1 = packetPtr->dataDecoded[dataPos] << 16 | packetPtr->dataDecoded[dataPos + 1] << 8 | packetPtr->dataDecoded[dataPos + 2];
      dataPos += 3;
    }
    if (idfield == 0x00 || idfield == 0x02)
    {
      packetPtr->deviceId2 = packetPtr->dataDecoded[dataPos] << 16 | packetPtr->dataDecoded[dataPos + 1] << 8 | packetPtr->dataDecoded[dataPos + 2];
      dataPos += 3;
    }
  }
  else
  {
    packetPtr->deviceId2 = packetPtr->dataDecoded[dataPos] << 16 | packetPtr->dataDecoded[dataPos + 1] << 8 | packetPtr->dataDecoded[dataPos + 2];
    dataPos += 3;
  }

  if (packetPtr->deviceId0 == 0 && packetPtr->deviceId1 == 0 && packetPtr->deviceId2 == 0)
    return false;

  // determine param0 present
  if (packetPtr->header & OPT0_MASK)
  {
    packetPtr->param0 = packetPtr->dataDecoded[dataPos];

    dataPos++;
  }

  // determine param1 present
  if (packetPtr->header & OPT1_MASK)
  {
    packetPtr->param1 = packetPtr->dataDecoded[dataPos];
    dataPos++;
  }

  // Get the two bytes of the opcode
  packetPtr->opcode = packetPtr->dataDecoded[dataPos] << 8 | packetPtr->dataDecoded[dataPos + 1];
  dataPos += 2;

  // Payload length
  packetPtr->len = packetPtr->dataDecoded[dataPos];
  if (packetPtr->len > MAX_PAYLOAD)
  {
    packetPtr->error = 1;
    return false;
  }

  dataPos++;
  packetPtr->payloadPos = dataPos;

  // Now we have parsed all the variable fields and know the total lenth of the message
  // with that we can determine if the message CRC is correct
  uint8_t mLen = packetPtr->payloadPos + packetPtr->len;

  if (checksum(packetPtr, mLen) != packetPtr->dataDecoded[mLen])
  {
    packetPtr->error = 2;
#if defined(CRC_FILTER)
    packetPtr->command = IthoUnknown;
    return false;
#endif
  }

  // Integrity gate: only dispatch to handlers (which change fan state, persist
  // remotes and feed RF status) when the frame passed the additive checksum
  // (error stays 0). Field parsing above already ran for every frame, so
  // rfloglevel sniffing still sees corrupt frames — they simply no longer
  // mutate device state. Previously, with CRC_FILTER disabled, any bit-flipped
  // frame was dispatched and acted on. (Real frames all pass this checksum;
  // verified against live RF traffic.)
  if (packetPtr->error != 0)
    return true;

  // handle command
  switch (packetPtr->opcode)
  {
  case IthoPacket::Type::BIND:
    handleBind(packetPtr);
    break;
  case IthoPacket::Type::LEVEL:
    handleLevel(packetPtr);
    break;
  case IthoPacket::Type::SETPOINT:
    handleLevel(packetPtr);
    break;
  case IthoPacket::Type::TIMER:
    handleTimer(packetPtr);
    break;
  case IthoPacket::Type::FAN31DA:
    handle31DA(packetPtr);
    break;
  case IthoPacket::Type::FAN31D9:
    handle31D9(packetPtr);
    break;
  case IthoPacket::Type::FILTER10D0:
    handle10D0(packetPtr);
    break;
  case IthoPacket::Type::REMOTESTATUS:
    handleRemotestatus(packetPtr);
    break;
  case IthoPacket::Type::TEMPHUM:
    handleTemphum(packetPtr);
    break;
  case IthoPacket::Type::CO2:
    handleCo2(packetPtr);
    break;
  case IthoPacket::Type::BATTERY:
    handleBattery(packetPtr);
    break;
  case IthoPacket::Type::PIR:
    handlePIR(packetPtr);
    break;
  case IthoPacket::Type::ZONETEMP:
    handleZoneTemp(packetPtr);
    break;
  case IthoPacket::Type::ZONESETPOINT:
    handleZoneSetpoint(packetPtr);
    break;
  case IthoPacket::Type::SYSTEMMODE:
    handleSystemMode(packetPtr);
    break;
  case IthoPacket::Type::DEVICEINFO:
    handleDeviceInfo(packetPtr);
    break;
  case IthoPacket::Type::SPIDERSTATUS:
    handleSpiderStatus(packetPtr);
    break;
  case IthoPacket::Type::RELAYDEMAND:
    handleRelayDemand(packetPtr);
    break;
  case IthoPacket::Type::KWHMETER:
    handleKwhMeter(packetPtr);
    break;
    // default:
    //   return false;
  }

  return true;
}

bool IthoCC1101::checkIthoCommand(IthoPacket *itho, const uint8_t commandBytes[])
{
  int len = 6;
  if (itho->dataDecoded[itho->payloadPos - 3] == 0x1F && itho->dataDecoded[itho->payloadPos - 2] == 0xC9)
    len = 2 + itho->dataDecoded[itho->payloadPos - 1] + 1;

  for (int i = 0; i < len; i++)
  {
    // if len = 6/7/8 12/13/14 18/19/20 24/25/26 30/31/32 36/37/38 etc... continue; those are the device ID bytes on Join/Leave messages
    if (i > 5 && (i % 6 == 0 || i % 6 == 1 || i % 6 == 2))
      continue;

    if (itho->dataDecoded[i + (itho->payloadPos - 3)] != commandBytes[i])
    {
      return false;
    }
  }
  return true;
}

// sendCommand -> sendRFCommand(0, command) results in backwards compatible behaviour
void IthoCC1101::sendCommand(IthoCommand command)
{
  sendRFCommand(0, command);
}

const uint8_t *IthoCC1101::getRemoteCmd(const RemoteTypes type, const IthoCommand command)
{

  const struct ihtoRemoteCmdMap *ihtoRemoteCmdMapPtr = ihtoRemoteCmdMapping;
  const struct ihtoRemoteCmdMap *ihtoRemoteCmdMapEndPtr = ihtoRemoteCmdMapping + sizeof(ihtoRemoteCmdMapping) / sizeof(ihtoRemoteCmdMapping[0]);
  while (ihtoRemoteCmdMapPtr < ihtoRemoteCmdMapEndPtr)
  {
    if (ihtoRemoteCmdMapPtr->type == type)
    {
      return *(ihtoRemoteCmdMapPtr->commandMapping + command);
    }
    ihtoRemoteCmdMapPtr++;
  }
  return nullptr;
}

void IthoCC1101::createMessageStart(IthoPacket *itho, CC1101Packet *packet)
{

  // fixed, set start structure in data buffer manually
  for (uint8_t i = 0; i < 7; i++)
  {
    packet->data[i] = 170;
  }
  packet->data[7] = 171;
  packet->data[8] = 254;
  packet->data[9] = 0;
  packet->data[10] = 179;
  packet->data[11] = 42;
  packet->data[12] = 171;
  packet->data[13] = 42;

  //[start of command specific data]
}

bool IthoCC1101::sendRFTimer(uint8_t remote_index, IthoCommand timerCmd, uint8_t minutes)
{
  // 22F3 03 xx 00 MM and 22F3 07 00 00 MM ...: byte 5 is the duration in minutes
  const uint8_t *base = getRemoteCmd(ithoRF.device[remote_index].remType, timerCmd);
  if (base == nullptr || minutes == 0)
    return false;
  if (!(base[0] == 0x22 && base[1] == 0xF3) || !(base[2] == 3 || base[2] == 7))
    return false; // DemandFlow and others: no minutes byte
  uint8_t buf[12];
  memcpy(buf, base, 2 + base[2] + 1);
  buf[5] = minutes;
  return sendRFCommand(remote_index, timerCmd, buf);
}

bool IthoCC1101::sendRFCommand(uint8_t remote_index, IthoCommand command, const uint8_t *cmdBytes)
{
  RFmessage message;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  if (ithoRF.device[remote_index].remType == RemoteTypes::RFLEGACY || ithoRF.device[remote_index].remType == RemoteTypes::RFLEGACY2)
  {
    if (cmdBytes != nullptr)
      return false;
    return sendLegacyCommand(remote_index, sourceId, command);
  }

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  if ((ithoRF.device[remote_index].remType == RemoteTypes::ORCON15LF01 || ithoRF.device[remote_index].remType == RemoteTypes::ORCONCO2) && command == IthoCommand::IthoJoin)
  {
    // Orcon 15RF broadcasts its join offer as: I <remote> 63:262142(NUL) --:-- 1FC9 ...
    // header 0x1C = I, addr0+addr1 (distinct from the Itho join, which is addr0+addr2).
    // deviceid0 is already set to sourceId above; addr1 is the NUL broadcast 0xFFFFFE.
    message.header = HEADER_RFT_BIDIRECTIONAL;
    message.deviceid1[0] = 0xFF;
    message.deviceid1[1] = 0xFF;
    message.deviceid1[2] = 0xFE;
  }
  else if (ithoRF.device[remote_index].bidirectional)
  {

    if (command == IthoCommand::IthoJoin || command == IthoCommand::IthoLeave)
    {
      message.header = HEADER_REMOTE_1FC9;
      message.deviceid2[0] = sourceId[0];
      message.deviceid2[1] = sourceId[1];
      message.deviceid2[2] = sourceId[2];
    }
    else
    {
      // Address the bound fan directly only when we actually have a valid target
      // (non-zero and not our own source ID). Otherwise fall back to a broadcast
      // command so a cloned / not-yet-bound remote still reaches a fan that trusts
      // its source ID (the real Itho/Orcon remotes also use the broadcast form).
      const uint8_t *dst = ithoRF.device[remote_index].destinationID;
      bool destValid = (dst[0] != 0 || dst[1] != 0 || dst[2] != 0) &&
                       !(dst[0] == sourceId[0] && dst[1] == sourceId[1] && dst[2] == sourceId[2]);
      if (destValid)
      {
        message.header = HEADER_RFT_BIDIRECTIONAL;
        message.deviceid1[0] = dst[0];
        message.deviceid1[1] = dst[1];
        message.deviceid1[2] = dst[2];
      }
      else
      {
        message.header = HEADER_REMOTE_CMD;
        message.deviceid2[0] = sourceId[0];
        message.deviceid2[1] = sourceId[1];
        message.deviceid2[2] = sourceId[2];
        ithoRF.device[remote_index].counter += 1;
        message.opt0 = ithoRF.device[remote_index].counter;
      }
    }
  }
  else
  {
    message.header = HEADER_REMOTE_CMD; // header of regular itho remote commands seems always to be 0x16 (message type: I, addr2, opt0)

    message.deviceid2[0] = sourceId[0];
    message.deviceid2[1] = sourceId[1];
    message.deviceid2[2] = sourceId[2];

    ithoRF.device[remote_index].counter += 1;
    message.opt0 = ithoRF.device[remote_index].counter;
  }

  message.command = cmdBytes != nullptr ? cmdBytes : getRemoteCmd(ithoRF.device[remote_index].remType, command);

  if (!message.command)
    return false; // command not supported by this remote type

  sendRFMessage(&message);
  return true;
}

int8_t IthoCC1101::sendJoinReply(uint8_t remote_index)
{

  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return -1;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  RFmessage message;

  message.header = HEADER_JOIN_REPLY;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = getRemoteCmd(ithoRF.device[remote_index].remType, IthoCommand::IthoJoinReply);

  if (!message.command)
    return -2;

  sendRFMessage(&message);

  return remote_index;
}

void IthoCC1101::sendBindConfirm(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  RFmessage message;

  message.header = HEADER_RFT_BIDIRECTIONAL; // 0x1C: I type, addr0+addr1

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &ithoMessageBindConfirmCommandBytes[0];

  sendRFMessage(&message);
}

void IthoCC1101::send1060()
{
  RFmessage message;

  message.header = HEADER_REMOTE_1FC9; // 0x18: I type, addr0+addr2 (self-addressed)

  message.deviceid0[0] = defaultID[0];
  message.deviceid0[1] = defaultID[1];
  message.deviceid0[2] = defaultID[2];

  message.deviceid2[0] = defaultID[0];
  message.deviceid2[1] = defaultID[1];
  message.deviceid2[2] = defaultID[2];

  message.command = &ithoMessageBatteryStatusCommandBytes[0];

  sendRFMessage(&message);
}

void IthoCC1101::send1298(uint8_t remote_index, uint16_t co2level)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  uint8_t command[] = {0x12, 0x98, 0x03, 0x00, (uint8_t)(co2level >> 8), (uint8_t)(co2level & 0xFF)};

  RFmessage message;
  message.header = HEADER_RFT_BIDIRECTIONAL;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &command[0];
  sendRFMessage(&message);
}

void IthoCC1101::send12A0(uint8_t remote_index, uint8_t humidity, int16_t temperature, int16_t dewpoint)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  uint8_t command[] = {0x12, 0xA0, 0x06, 0x00, humidity,
                       (uint8_t)(temperature >> 8), (uint8_t)(temperature & 0xFF),
                       (uint8_t)(dewpoint >> 8), (uint8_t)(dewpoint & 0xFF)};

  RFmessage message;
  message.header = HEADER_RFT_BIDIRECTIONAL;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &command[0];
  sendRFMessage(&message);
}

void IthoCC1101::send31E0(uint8_t remote_index, uint8_t zone, uint8_t demand, uint8_t flags)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  // Orcon CO2 sensor format: zone 0 block followed by the constant zone 1 block it always sends
  uint8_t command[] = {0x31, 0xE0, 0x08, zone, 0x00, demand, flags, 0x01, 0x00, 0xAA, 0x00};
  if (ithoRF.device[remote_index].remType != RemoteTypes::ORCONCO2)
    command[2] = 0x04;

  RFmessage message;
  message.header = HEADER_RFT_BIDIRECTIONAL;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &command[0];
  sendRFMessage(&message);
}

void IthoCC1101::sendRQ31DA(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  const uint8_t command[] = {0x31, 0xDA, 0x01, 0x00};

  RFmessage message;
  message.header = HEADER_RQ_BIDIRECTIONAL;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &command[0];
  sendRFMessage(&message);
}

void IthoCC1101::sendRQ(const uint8_t src[3], const uint8_t dest[3], const uint8_t *command)
{
  RFmessage message;
  message.header = HEADER_RQ_BIDIRECTIONAL;
  memcpy(message.deviceid0, src != nullptr ? src : defaultID, 3);
  memcpy(message.deviceid1, dest, 3);
  message.command = command;
  // one frame only: the reply comes within tens of ms and would be lost during the repeats
  const uint8_t tries = sendTries;
  sendTries = 1;
  sendRFMessage(&message);
  sendTries = tries;
}

// 10E0 identity of the emulated Orcon CO2 sensor, broadcast like the real one (I, addr0 + addr1 FF:FF:FE)
void IthoCC1101::sendOrconCO2DeviceInfo(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  const uint8_t *s = ithoRF.device[remote_index].sourceID;
  const bool noSource = s[0] == 0 && s[1] == 0 && s[2] == 0;

  RFmessage message;
  message.header = HEADER_RFT_BIDIRECTIONAL;
  for (uint8_t i = 0; i < 3; i++)
    message.deviceid0[i] = noSource ? defaultID[i] : s[i];
  message.deviceid1[0] = 0xFF;
  message.deviceid1[1] = 0xFF;
  message.deviceid1[2] = 0xFE;
  message.command = orconCO2MessageDeviceInfoBytes;
  sendRFMessage(&message);
}

// Orcon short fan status: 31D9 003 00 00 <mode>. to == nullptr broadcasts it (I, addr0 + addr2), otherwise RP or I to one device
void IthoCC1101::send31D9Orcon(uint8_t mode, const uint8_t to[3], bool reply)
{
  uint8_t command[] = {0x31, 0xD9, 0x03, 0x00, 0x00, mode};
  if (to != nullptr)
  {
    send31DATo(command, to, reply);
    return;
  }
  // as captured from an MVS-15: I <fan> --:------ <fan> 31D9 003, no sequence byte
  RFmessage message;
  message.header = HEADER_10E0; // 0x18: I, addr0 + addr2
  for (uint8_t i = 0; i < 3; i++)
  {
    message.deviceid0[i] = defaultID[i];
    message.deviceid2[i] = defaultID[i];
  }
  message.command = command;
  sendRFMessage(&message);
}

void IthoCC1101::sendRQ31D9(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  const uint8_t command[] = {0x31, 0xD9, 0x01, 0x00};

  RFmessage message;
  message.header = HEADER_RQ_BIDIRECTIONAL;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &command[0];
  sendRFMessage(&message);
}

void IthoCC1101::sendRQ10D0(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  const uint8_t command[] = {0x10, 0xD0, 0x01, 0x00};

  RFmessage message;
  message.header = HEADER_RQ_BIDIRECTIONAL;

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid1[0] = ithoRF.device[remote_index].destinationID[0];
  message.deviceid1[1] = ithoRF.device[remote_index].destinationID[1];
  message.deviceid1[2] = ithoRF.device[remote_index].destinationID[2];

  message.command = &command[0];
  sendRFMessage(&message);
}

// Filter reset as sent by an RFT-RV remote: W 10D0 002 15FF, addr0 = remote, addr1 = unit (captured by a user, issue #362).
// Whether the unit accepts it is not confirmed. Needs a joined remote with a destination id.
bool IthoCC1101::sendW10D0FilterReset(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;

  const uint8_t *s = ithoRF.device[remote_index].sourceID;
  const uint8_t *d = ithoRF.device[remote_index].destinationID;
  if ((s[0] == 0 && s[1] == 0 && s[2] == 0) || (d[0] == 0 && d[1] == 0 && d[2] == 0))
    return false;

  const uint8_t command[] = {0x10, 0xD0, 0x02, 0x15, 0xFF};

  RFmessage message;
  message.header = HEADER_JOIN_REPLY; // 0x2C: W, addr0+addr1
  for (uint8_t i = 0; i < 3; i++)
  {
    message.deviceid0[i] = s[i];
    message.deviceid1[i] = d[i];
  }
  message.command = &command[0];
  sendRFMessage(&message);
  return true;
}

bool IthoCC1101::send2E10(uint8_t remote_index, IthoCommand command)
{
  // if (remote_index > MAX_NUM_OF_REMOTES - 1)
  //   return;

  uint8_t sourceId[3]{};
  if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  {
    sourceId[0] = defaultID[0];
    sourceId[1] = defaultID[1];
    sourceId[2] = defaultID[2];
  }
  else
  {
    sourceId[0] = ithoRF.device[remote_index].sourceID[0];
    sourceId[1] = ithoRF.device[remote_index].sourceID[1];
    sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  }

  RFmessage message;
  message.header = HEADER_2E10; // header of regular itho remote commands seems always to be 0x16 (message type: I, addr2, opt0)

  message.deviceid2[0] = sourceId[0];
  message.deviceid2[1] = sourceId[1];
  message.deviceid2[2] = sourceId[2];

  ithoRF.device[remote_index].counter += 1;
  message.opt0 = ithoRF.device[remote_index].counter;

  message.command = getRemoteCmd(ithoRF.device[remote_index].remType, command);

  if (!message.command)
    return false;

  sendRFMessage(&message);
  return true;
}

void IthoCC1101::send10E0()
{
  // H:18 RQ P0:-- P1:-- 96,A4,3B --,--,-- 96,A4,3B 10E0 26:00,0x00,0x01,0x00,0x1B,0x31,0x19,0x01,0xFE,0xFF,0xFF,0xFF,0xFF,0xFF,0x0E,0x05,0x07,0xE2,0x43,0x56,0x45,0x2D,0x52,0x46,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
  // if (remote_index > MAX_NUM_OF_REMOTES - 1)
  //   return;

  uint8_t sourceId[3]{};
  // if (ithoRF.device[remote_index].sourceID[0] == 0 && ithoRF.device[remote_index].sourceID[1] == 0 && ithoRF.device[remote_index].sourceID[2] == 0)
  // {
  sourceId[0] = defaultID[0];
  sourceId[1] = defaultID[1];
  sourceId[2] = defaultID[2];
  // }
  // else
  // {
  //   sourceId[0] = ithoRF.device[remote_index].sourceID[0];
  //   sourceId[1] = ithoRF.device[remote_index].sourceID[1];
  //   sourceId[2] = ithoRF.device[remote_index].sourceID[2];
  // }

  RFmessage message;

  message.header = HEADER_10E0; // 0x18 // 0b00011000

  message.deviceid0[0] = sourceId[0];
  message.deviceid0[1] = sourceId[1];
  message.deviceid0[2] = sourceId[2];

  message.deviceid2[0] = sourceId[0];
  message.deviceid2[1] = sourceId[1];
  message.deviceid2[2] = sourceId[2];

  // NRG-ITHO
  // const uint8_t command[] = {0x10, 0xE0, 0x26, 0x00, 0x00, 0x01, 0x00, 0x1B, 0x31, 0x19, 0x01, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x1D, 0x04, 0x07, 0xE3, 0x4E, 0x52, 0x47, 0x2D, 0x49, 0x54, 0x48, 0x4F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  // original
  const uint8_t command[] = {0x10, 0xE0, 0x26, 0x00, 0x00, 0x01, 0x00, 0x1B, 0x31, 0x19, 0x01, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x0E, 0x05, 0x07, 0xE2, 0x43, 0x56, 0x45, 0x2D, 0x52, 0x46, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

  message.command = &command[0];

  sendRFMessage(&message);
}

void IthoCC1101::send31D9(uint8_t speedstatus, uint8_t info)
{
  // 0x31, 0xD9, 0x11, 0x00, 0x06, 0xAD, Z, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00
  // 0x00, 0x86, 0x23, 0x07, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00
  // low:
  // 00,06,0F,00,20,20,20,20,20,20,20,20,20,20,20,20,00
  //       0x80, 0x82, 0xB1, 0xD9, 0x01, 0x10, 0x86, 0x04, 0x0A, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00, 0x4F
  uint8_t command[] = {0x31, 0xD9, 0x11, 0x00, 0x06, 0x00, 0x0A, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00};

  // command[4] = 0x06 | info;
  command[5] = speedstatus;

  send31D9(command);
}
void IthoCC1101::send31D9(uint8_t *command)
{

  RFmessage message;
  message.header = HEADER_31D9; // header of regular itho remote commands seems always to be 0x16 (message type: I, addr2, opt0)

  message.deviceid0[0] = defaultID[0];
  message.deviceid0[1] = defaultID[1];
  message.deviceid0[2] = defaultID[2];

  message.deviceid2[0] = defaultID[0];
  message.deviceid2[1] = defaultID[1];
  message.deviceid2[2] = defaultID[2];

  counter += 1;
  message.opt0 = counter;

  message.command = command;

  sendRFMessage(&message);
}
void IthoCC1101::send31DA(uint8_t faninfo, uint8_t timer_remaining)
{
  // low?
  // 0x31, 0xDA,0x1D,0x00,0xC8,0x40,0x02,0x89,0x34,0xEF,0x7F,0xFF,0x7F,0xFF,0x7F,0xFF,0x7F,0xFF,0xF8,0x08,0xEF,0x01,0xC6,0x00,0x00,0x00,0xEF,0xEF,0x7F,0xFF,0x7F,0xFF
  // command[4] == air quality
  // command[5] == air quality based on
  // command[21] == fan info (mode)
  // command[24] == timer min remaining
  //
  /*
    {0X0B, "timer 1"},
    {0X0C, "timer 2"},
    {0X0D, "timer 3"},
    {0X0E, "timer 4"},
    {0X0F, "timer 5"},
    {0X10, "timer 6"},
    {0X11, "timer 7"},
    {0X12, "timer 8"},
    {0X13, "timer 9"},
    {0X14, "timer 10"},
  */
  //
  //                   0xB1, 0xDA, 0x01, 0x1C, 0xC8, 0x40, 0x03, 0xB3, 0x38, 0xEF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0xF8, 0x08, 0xEF, 0x01, 0x01, 0x00, 0x00, 0x00, 0xEF, 0xEF, 0x7F, 0xFF, 0x7F, 0xFF
  // uint8_t orgcmd = {0x31, 0xDA, 0x1D, 0x00, 0xC8, 0x40, 0x02, 0x89, 0x34, 0xEF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0xF8, 0x08, 0xEF, 0x01, 0xC6, 0x00, 0x00, 0x00, 0xEF, 0xEF, 0x7F, 0xFF, 0x7F, 0xFF};
  uint8_t command[] = {0x31, 0xDA, 0x1D, 0x00, 0xC8, 0x40, 0xEF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0x7F, 0xFF, 0xEF, 0xF8, 0x08, 0xEF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEF, 0xEF, 0x7F, 0xFF, 0x7F, 0xFF};
  command[21] = faninfo;
  if (faninfo > 0X0A && faninfo < 0X15)
  {
    command[24] = timer_remaining;
  }

  send31DA(&command[0]);
}
void IthoCC1101::send31DA(uint8_t *command)
{

  RFmessage message;
  message.header = HEADER_31DA; // 31DA request has a different structure ie.: H:0C RQ P0:-- P1:-- 97,28,55 96,A4,3B --,--,-- 31DA 01:00 (cmd:unknown)

  message.deviceid0[0] = defaultID[0];
  message.deviceid0[1] = defaultID[1];
  message.deviceid0[2] = defaultID[2];

  message.deviceid2[0] = defaultID[0];
  message.deviceid2[1] = defaultID[1];
  message.deviceid2[2] = defaultID[2];

  message.command = &command[0];

  sendRFMessage(&message);
}
// 31DA to one device, the way an Itho fan answers a bound remote (captured 2026-10-22): RP 31DA to its
// RQ 31DA, and I 31DA addressed to it after a command
void IthoCC1101::send31DATo(uint8_t *command, const uint8_t to[3], bool reply)
{
  RFmessage message;
  message.header = reply ? HEADER_RP_BIDIRECTIONAL : HEADER_RFT_BIDIRECTIONAL;

  message.deviceid0[0] = defaultID[0];
  message.deviceid0[1] = defaultID[1];
  message.deviceid0[2] = defaultID[2];

  message.deviceid1[0] = to[0];
  message.deviceid1[1] = to[1];
  message.deviceid1[2] = to[2];

  message.command = &command[0];

  sendRFMessage(&message);
}
//<HEADER> <addr0> <addr1> <addr2> <param0> <param1> <OPCODE> <LENGTH> <PAYLOAD> <CHECKSUM>
// rewrite: uint8_t header, uint32_t deviceid0, uint32_t deviceid1, uint32_t deviceid2, uint8_t opt0, uint8_t opt1, uint8_t opcode*, uint8_t len*, uint8_t* command
void IthoCC1101::sendRFMessage(RFmessage *message)
{

  if (message->header == 0xC0) // header not set
    return;
  if (message->command == nullptr)
    return;

  CC1101Packet CC1101Message;
  IthoPacket ithoPacket;

  uint8_t delaytime = 40;

  // itho = ithoPacket
  // packet = CC1101Message
  // set start message structure
  createMessageStart(&ithoPacket, &CC1101Message);

  uint8_t messagePos = 0;
  // set message structure, for itho RF remotes this seems to be always 0x16
  ithoPacket.dataDecoded[messagePos] = message->header;

  // set deviceIDs based on header bits xxxxAAxx
  if ((message->header & DEVICEID_MASK) ^ 0x4) // true if AA bits are 00, 10 or 11
  {
    ithoPacket.dataDecoded[++messagePos] = message->deviceid0[0];
    ithoPacket.dataDecoded[++messagePos] = message->deviceid0[1];
    ithoPacket.dataDecoded[++messagePos] = message->deviceid0[2];
  }
  if (((message->header & DEVICEID_MASK) == 0) || ((message->header & DEVICEID_MASK) == DEVICEID_MASK)) // true if AA bits are 00 or 11
  {
    ithoPacket.dataDecoded[++messagePos] = message->deviceid1[0];
    ithoPacket.dataDecoded[++messagePos] = message->deviceid1[1];
    ithoPacket.dataDecoded[++messagePos] = message->deviceid1[2];
  }
  if (((message->header & DEVICEID_MASK)) != DEVICEID_MASK) // true if AA bits are 00, 01 or 10
  {
    ithoPacket.dataDecoded[++messagePos] = message->deviceid2[0];
    ithoPacket.dataDecoded[++messagePos] = message->deviceid2[1];
    ithoPacket.dataDecoded[++messagePos] = message->deviceid2[2];
  }

  // set option fields
  if (message->header & OPT0_MASK)
  {
    ithoPacket.dataDecoded[++messagePos] = message->opt0;
  }
  if (message->header & OPT1_MASK)
  {
    ithoPacket.dataDecoded[++messagePos] = message->opt1;
  }

  // determine command length
  const uint8_t command_len = message->command[2];
  const uint16_t opcode = message->command[0] << 8 | message->command[1];

  uint8_t sourceId[3]{0};
  if (opcode == 0x1FC9)
  {
    if (message->header == HEADER_REMOTE_CMD)
    {
      sourceId[0] = message->deviceid2[0];
      sourceId[1] = message->deviceid2[1];
      sourceId[2] = message->deviceid2[2];
    }
    else if (message->header == HEADER_JOIN_REPLY || message->header == HEADER_REMOTE_1FC9 || message->header == HEADER_RFT_BIDIRECTIONAL)
    {
      sourceId[0] = message->deviceid0[0];
      sourceId[1] = message->deviceid0[1];
      sourceId[2] = message->deviceid0[2];
    }
  }
  for (int i = 0; i < 2 + command_len + 1; i++)
  {
    ithoPacket.dataDecoded[++messagePos] = message->command[i];
    if (i > 5 && opcode == 0x1FC9)
    {
      // command bytes locations with ID in Join/Leave messages: 6/7/8 12/13/14 18/19/20 24/25/26 30/31/32 36/37/38 etc
      if (i % 6 == 0 || i % 6 == 1 || i % 6 == 2)
      {
        ithoPacket.dataDecoded[messagePos] = sourceId[i % 6];
      }
    }
  }

  // timer could be made configurable
  // if (command == IthoTimerUser)
  // {
  //   ithoPacket.dataDecoded[10] = timer_value;
  // }

  // set checksum (used to be called counter2)
  ++messagePos;
  ithoPacket.dataDecoded[messagePos] = checksum(&ithoPacket, messagePos);

  ithoPacket.length = messagePos + 1;

  CC1101Message.length = messageEncode(&ithoPacket, &CC1101Message);
  CC1101Message.length += 1;

  // set end byte based on decoded message length parity
  // even IthoPacketLen → 0xAC, odd → 0xCA
  if (ithoPacket.length % 2 == 0)
  {
    CC1101Message.data[CC1101Message.length] = 0xAC;
  }
  else
  {
    CC1101Message.data[CC1101Message.length] = 0xCA;
  }

  CC1101Message.length += 1;

  // set end 'noise'
  for (uint8_t i = CC1101Message.length; i < CC1101Message.length + 7; i++)
  {
    CC1101Message.data[i] = 0xAA;
  }
  CC1101Message.length += 7;

  CC1101MessageLen = CC1101Message.length;
  IthoPacketLen = ithoPacket.length;

  // send messages (caller serializes radio access against receivePacket())
  for (int i = 0; i < sendTries; i++)
  {

    // message2
    initSendMessage(CC1101Message.length);
    sendData(&CC1101Message);

    finishTransfer();
    if (i < sendTries - 1)
      delay(delaytime);
  }
  initReceive();
}

/*
   Counter2 is the decimal sum of all bytes in decoded form from
   deviceType up to the last byte before counter2 subtracted
   from zero.
*/
uint8_t IthoCC1101::checksum(IthoPacket *itho, uint8_t len)
{

  uint8_t val = 0;

  for (uint8_t i = 0; i < len; i++)
  {
    val += itho->dataDecoded[i];
  }

  return 0 - val;
}

// Compile-time encode table (flash/.rodata): each nibble m=(m3 m2 m1 m0) maps to
// its fixed 10-bit group [m0 ~m0 m1 ~m1 m2 ~m2 m3 ~m3 1 0] — the data bits
// low-to-nibble-high, each followed by its complement, then the "10" framing.
namespace
{
  struct EncodeLUT
  {
    uint16_t group[16];
    constexpr EncodeLUT() : group{}
    {
      for (int m = 0; m < 16; m++)
      {
        int m0 = m & 1, m1 = (m >> 1) & 1, m2 = (m >> 2) & 1, m3 = (m >> 3) & 1;
        group[m] = (uint16_t)((m0 << 9) | ((m0 ^ 1) << 8) | (m1 << 7) | ((m1 ^ 1) << 6) |
                              (m2 << 5) | ((m2 ^ 1) << 4) | (m3 << 3) | ((m3 ^ 1) << 2) | (1 << 1));
      }
    }
  };
  constexpr EncodeLUT kEncodeLUT{};
}

// Encodes each decoded byte to 20 raw bits via the nibble->group LUT (2 decoded
// bytes = exactly 5 raw bytes, the same alignment the decoder exploits).
// Byte-identical to the previous per-bit implementation for every payload
// (verified: test/test_native_rf_decode fuzzes both against each other, incl.
// the returned last-index). Writes are bounded so a pathologically long message
// can't overrun packet->data[] — sendRFMessage appends an end byte + 7 noise
// bytes after the returned index, so 8 bytes of headroom are reserved. Real
// messages are far under this; the previous implementation had no such guard.
uint8_t IthoCC1101::messageEncode(IthoPacket *itho, CC1101Packet *packet)
{
  // start at index 14; the first 14 bytes are set manually by createMessageStart
  for (unsigned int i = 14; i < sizeof(packet->data) / sizeof(packet->data[0]); i++)
    packet->data[i] = 0;

  const int maxIdx = (int)(sizeof(packet->data) / sizeof(packet->data[0])) - 1 - 8;
  int outIdx = 14;
  uint64_t acc = 0;
  int accBits = 0;
  for (uint8_t k = 0; k < itho->length && outIdx <= maxIdx; k++)
  {
    uint32_t bits20 = ((uint32_t)kEncodeLUT.group[itho->dataDecoded[k] >> 4] << 10) |
                      kEncodeLUT.group[itho->dataDecoded[k] & 0x0F];
    acc = (acc << 20) | bits20;
    accBits += 20;
    while (accBits >= 8 && outIdx <= maxIdx)
    {
      packet->data[outIdx++] = (uint8_t)((acc >> (accBits - 8)) & 0xFF);
      accBits -= 8;
    }
  }
  // closing framing: pad the final partial byte with "1 0" pairs for DC balance
  if (accBits > 0 && outIdx <= maxIdx)
  {
    while (accBits < 8)
    {
      acc = (acc << 2) | 0x2;
      accBits += 2;
    }
    packet->data[outIdx++] = (uint8_t)((acc >> (accBits - 8)) & 0xFF);
  }

  return (uint8_t)(outIdx - 1);
}

// Compile-time decode table (lands in flash/.rodata, no runtime init).
// The RAMSES bit encoding maps 1 decoded byte -> 20 raw bits, so 2 decoded
// bytes occupy exactly 5 raw bytes and every 5-byte boundary re-aligns to a
// group boundary. Each 10-bit group is [d x d x d x d x b b]: 4 data bits at
// even positions, 4 "redundancy" bits at odd positions, and 2 trailing framing
// bits. Only the data bits carry information; the odd/framing bits are NOT a
// reliable per-frame integrity signal (real Itho/Orcon frames do not carry the
// (bit,~bit) complement + "10" framing that this firmware's messageEncode
// emits), so the decoder simply ignores them, as the original did.
//   decode[c] : for the 8 data/redundancy bits of a group (c), the reversed
//               data nibble (first data bit -> nibble bit0).
namespace
{
  struct DecodeLUT
  {
    uint8_t decode[256];
    constexpr DecodeLUT() : decode{}
    {
      for (int c = 0; c < 256; c++)
        decode[c] = (uint8_t)(((c >> 7) & 1) | (((c >> 5) & 1) << 1) |
                              (((c >> 3) & 1) << 2) | (((c >> 1) & 1) << 3));
    }
  };
  constexpr DecodeLUT kDecodeLUT{};

  // Worst case: MAX_RAW raw bytes -> floor(MAX_RAW*8/10) groups -> up to
  // ceil(groups*4/8) decoded bytes. For MAX_RAW=162 that is index 64 < 82.
  // This guards the implicit margin if either constant changes.
  static_assert(((MAX_RAW * 8 / 10) * 4 + 7) / 8 <= MAX_DECODED,
                "decoded output can exceed dataDecoded[] for this MAX_RAW");
}

// Reverses messageEncode. Byte-identical to the previous per-bit implementation
// for every input (verified: test/test_native_rf_decode fuzzes both against
// each other over all lengths incl. garbage). The previous version's dead
// odd-bit "check" bookkeeping and the input-buffer clear (unused; the clear only
// widened the ISR/decoder race window) have been removed.
void IthoCC1101::messageDecode(CC1101Packet *packet, IthoPacket *packetPtr)
{
  packetPtr->length = 0;
  int lenInbuf = packet->length;
  lenInbuf -= STARTBYTE; // correct for sync byte pos
  while (lenInbuf >= 5)
  {
    lenInbuf -= 5;
    packetPtr->length += 2;
  }
  if (lenInbuf >= 3)
  {
    packetPtr->length++;
  }

  for (unsigned int i = 0; i < sizeof(packetPtr->dataDecoded) / sizeof(packetPtr->dataDecoded[0]); i++)
  {
    packetPtr->dataDecoded[i] = 0;
  }

  const uint8_t *in = &packet->data[STARTBYTE];
  int n = (int)packet->length - STARTBYTE;
  if (n < 0)
    n = 0;
  int blocks = n / 5;
  int rem = n - blocks * 5;
  uint8_t *out = packetPtr->dataDecoded;

  for (int b = 0; b < blocks; b++, in += 5, out += 2)
  {
    // byte loads only (Xtensa-safe, no unaligned 32-bit access): the 40-bit
    // block is hi (bytes 0..3) + lo (byte 4).
    uint32_t hi = ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
                  ((uint32_t)in[2] << 8) | (uint32_t)in[3];
    uint32_t lo = in[4];
    uint8_t c0 = (uint8_t)(hi >> 24);
    uint8_t c1 = (uint8_t)((hi >> 14) & 0xFF);
    uint8_t c2 = (uint8_t)((hi >> 4) & 0xFF);
    uint8_t c3 = (uint8_t)(((hi << 6) | (lo >> 2)) & 0xFF);
    out[0] = (uint8_t)((kDecodeLUT.decode[c0] << 4) | kDecodeLUT.decode[c1]);
    out[1] = (uint8_t)((kDecodeLUT.decode[c2] << 4) | kDecodeLUT.decode[c3]);
  }

  if (rem)
  {
    // tail (1..4 raw bytes): replicate the original bit loop exactly. At any
    // 5-byte boundary the decoder state is in_bitcounter==0, out_j==4, out at
    // block-relative byte 0.
    uint8_t out_i = 0;
    uint8_t out_j = 4;
    uint8_t in_bitcounter = 0;
    for (int i = 0; i < rem; i++)
    {
      uint8_t byte = in[i];
      for (int j = 7; j > -1; j--)
      {
        if ((in_bitcounter & 1) == 0 && in_bitcounter < 8)
        {
          uint8_t x = (uint8_t)((byte >> j) & 1u);
          out[out_i] = out[out_i] | (uint8_t)(x << out_j);
          out_j += 1;
          if (out_j > 7)
            out_j = 0;
          if (out_j == 4)
            out_i += 1;
        }
        in_bitcounter += 1;
        if (in_bitcounter > 9)
          in_bitcounter = 0;
      }
    }
  }
}

uint8_t IthoCC1101::getChipVersion()
{
  // try to find the CC1101 chip: plain reads, then after a manual reset, then at 1 MHz SPI
  for (uint8_t attempt = 0; attempt < 3; attempt++)
  {
    if (attempt == 2)
      setSpiClock(1000000);
    if (attempt > 0)
    {
      reset();
      delay(10);
    }
    for (uint8_t i = 0; i < 10; i++)
    {
      chipVersion = CC1101::getChipVersion();
      if ((chipVersion == CC1101_VERSION_CURRENT) || (chipVersion == CC1101_VERSION_LEGACY) || (chipVersion == CC1101_VERSION_CLONE))
      {
        detectAttempt = attempt;
        return chipVersion;
      }
      delay(10);
    }
  }
  detectAttempt = 3; // no known version read
  return chipVersion;
}

// bool IthoCC1101::checkID(const uint8_t *id)
// {
//   for (uint8_t i = 0; i < 3; i++)
//     if (id[i] != packetPtr->deviceId2[i])
//       return false;
//   return true;
// }

String IthoCC1101::getLastIDstr(IthoPacket *packetPtr, bool ashex)
{
  String str;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;

  int8_t id[3];
  id[0] = tempID >> 16 & 0xFF;
  id[1] = tempID >> 8 & 0xFF;
  id[2] = tempID & 0xFF;

  for (uint8_t i = 0; i < 3; i++)
  {
    if (ashex)
      str += String(id[i], HEX);
    else
      str += String(id[i]);
    if (i < 2)
      str += ",";
  }
  return str;
}

uint8_t *IthoCC1101::getLastID(IthoPacket *packetPtr)
{
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;

  static uint8_t id[3];
  id[0] = tempID >> 16 & 0xFF;
  id[1] = tempID >> 8 & 0xFF;
  id[2] = tempID & 0xFF;

  return id;
}

// String IthoCC1101::getLastMessagestr(bool ashex)
// {
//   String str = "Length=" + String(inMessage.length) + ".";
//   for (uint8_t i = 0; i < inMessage.length; i++)
//   {
//     if (ashex)
//       str += String(inMessage.data[i], HEX);
//     else
//       str += String(inMessage.data[i]);
//     if (i < inMessage.length - 1)
//       str += ":";
//   }
//   return str;
// }

String IthoCC1101::LastMessageDecoded(IthoPacket *packetPtr)
{

  String str;

  if (packetPtr->length > 11)
  {

    char bufhead[10]{};
    snprintf(bufhead, sizeof(bufhead), "H:%02X ", packetPtr->header);
    str += String(bufhead);

    str += String(MsgType[(packetPtr->header >> 4) & 0x3]);

    str += " P0:";
    if (packetPtr->header & 2)
    {
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%02X ", packetPtr->param0);
      str += String(buf);
    }
    else
    {
      str += "--";
    }

    str += " P1:";
    if (packetPtr->header & 1)
    {
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%02X ", packetPtr->param1);
      str += String(buf);
    }
    else
    {
      str += "--";
    }

    if (packetPtr->deviceId0 == 0)
    {
      str += " --,--,--";
    }
    else
    {
      str += " ";
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%02X,%02X,%02X", static_cast<uint8_t>(packetPtr->deviceId0 >> 16 & 0xFF), static_cast<uint8_t>(packetPtr->deviceId0 >> 8 & 0xFF), static_cast<uint8_t>(packetPtr->deviceId0 & 0xFF));
      str += String(buf);
    }
    if (packetPtr->deviceId1 == 0)
    {
      str += " --,--,--";
    }
    else
    {
      str += " ";
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%02X,%02X,%02X", static_cast<uint8_t>(packetPtr->deviceId1 >> 16 & 0xFF), static_cast<uint8_t>(packetPtr->deviceId1 >> 8 & 0xFF), static_cast<uint8_t>(packetPtr->deviceId1 & 0xFF));
      str += String(buf);
    }
    if (packetPtr->deviceId2 == 0)
    {
      str += " --,--,--";
    }
    else
    {
      str += " ";
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%02X,%02X,%02X", static_cast<uint8_t>(packetPtr->deviceId2 >> 16 & 0xFF), static_cast<uint8_t>(packetPtr->deviceId2 >> 8 & 0xFF), static_cast<uint8_t>(packetPtr->deviceId2 & 0xFF));
      str += String(buf);
    }

    str += " ";

    char buf[10]{};
    snprintf(buf, sizeof(buf), "%04X", packetPtr->opcode);
    str += String(buf);

    str += " ";
    snprintf(buf, sizeof(buf), "%02X", packetPtr->len);
    str += String(buf);
    str += ":";

    // Clamp to the decoded buffer. A corrupt/noise frame can carry a len byte
    // far larger than the payload actually present (parseMessage rejects
    // len > MAX_PAYLOAD but still sets it, and this logging path runs on every
    // sniffed frame at rfloglevel 3), which would otherwise read past
    // dataDecoded[].
    int payloadEnd = packetPtr->payloadPos + packetPtr->len;
    if (payloadEnd > (int)sizeof(packetPtr->dataDecoded))
      payloadEnd = (int)sizeof(packetPtr->dataDecoded);
    for (int i = packetPtr->payloadPos; i < payloadEnd; i++)
    {
      snprintf(buf, sizeof(buf), "%02X", packetPtr->dataDecoded[i]);
      str += String(buf);
      if (i < payloadEnd - 1)
      {
        str += ",";
      }
    }
    // str += "\n";
  }
  else
  {
    for (uint8_t i = 0; i < packetPtr->length; i++)
    {
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%02X", packetPtr->dataDecoded[i]);
      str += String(buf);
      if (i < packetPtr->length - 1)
        str += ",";
    }
  }
  // str += "\n";
  return str;
}

bool IthoCC1101::addRFDevice(uint8_t byte0, uint8_t byte1, uint8_t byte2, RemoteTypes remType, bool bidirectional)
{
  if (!bindAllowed)
    return false;
  if (checkRFDevice(byte0, byte1, byte2))
    return false; // device already registered

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == 0 && item.destinationID[1] == 0 && item.destinationID[2] == 0)
    { // pick the first available slot
      item.destinationID[0] = byte0;
      item.destinationID[1] = byte1;
      item.destinationID[2] = byte2;
      item.remType = remType;
      item.bidirectional = bidirectional;
      item.timestamp = (time_t)0;

      ithoRF.count++;
      return true;
    }
  }
  return false;
}

bool IthoCC1101::updateSourceID(uint8_t byte0, uint8_t byte1, uint8_t byte2, uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;

  ithoRF.device[remote_index].sourceID[0] = byte0;
  ithoRF.device[remote_index].sourceID[1] = byte1;
  ithoRF.device[remote_index].sourceID[2] = byte2;

  return true;
}

bool IthoCC1101::updateDestinationID(uint8_t byte0, uint8_t byte1, uint8_t byte2, uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;

  ithoRF.device[remote_index].destinationID[0] = byte0;
  ithoRF.device[remote_index].destinationID[1] = byte1;
  ithoRF.device[remote_index].destinationID[2] = byte2;

  return true;
}

String IthoCC1101::getSourceID(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return "remote_index out of bounds";

  String str;

  for (uint8_t i = 0; i < 3; i++)
  {
    str += String(ithoRF.device[remote_index].sourceID[i], HEX);

    if (i < 2)
      str += ",";
  }
  return str;
}

String IthoCC1101::getDestinationID(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return "remote_index out of bounds";

  String str;
  for (uint8_t i = 0; i < 3; i++)
  {
    str += String(ithoRF.device[remote_index].destinationID[i], HEX);

    if (i < 2)
      str += ",";
  }
  return str;
}

bool IthoCC1101::updateRFDevice(uint8_t remote_index, uint8_t byte0, uint8_t byte1, uint8_t byte2, RemoteTypes deviceType, bool bidirectional)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;

  ithoRF.device[remote_index].destinationID[0] = byte0;
  ithoRF.device[remote_index].destinationID[1] = byte1;
  ithoRF.device[remote_index].destinationID[2] = byte2;
  ithoRF.device[remote_index].remType = deviceType;
  ithoRF.device[remote_index].bidirectional = bidirectional;
  ithoRF.device[remote_index].lastCommand = IthoUnknown;
  ithoRF.device[remote_index].timestamp = (time_t)0;
  ithoRF.device[remote_index].co2 = 0xEFFF;
  ithoRF.device[remote_index].temp = 0xEFFF;
  ithoRF.device[remote_index].hum = 0xEFFF;
  ithoRF.device[remote_index].dewpoint = 0xEFFF;
  ithoRF.device[remote_index].battery = 0xEFFF;
  ithoRF.device[remote_index].setpoint = 0xEFFF;
  ithoRF.device[remote_index].setpointCool = 0xEFFF;
  ithoRF.device[remote_index].spiderFlags = 0xEF;
  ithoRF.device[remote_index].demand = 0xFF;
  ithoRF.device[remote_index].ventDemand = 0xFF;
  ithoRF.device[remote_index].ventZone = 0xFF;
  ithoRF.device[remote_index].ventFlags = 0xFF;
  ithoRF.device[remote_index].thermostat = false;
  ithoRF.device[remote_index].setpointCmd = 0xEFFF;
  memset(ithoRF.device[remote_index].controllerID, 0, 3);
  ithoRF.device[remote_index].zone = 0xFF;

  if (remote_index > ithoRF.count)
    ithoRF.count = remote_index;

  return true;
}

bool IthoCC1101::updateRFDeviceType(RemoteTypes deviceType, uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;

  ithoRF.device[remote_index].remType = deviceType;

  return true;
}

bool IthoCC1101::removeRFDevice(uint8_t byte0, uint8_t byte1, uint8_t byte2)
{
  if (!bindAllowed)
    return false;
  if (!checkRFDevice(byte0, byte1, byte2))
    return false; // device not registered

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.sourceID[0] = 0;
      item.sourceID[1] = 0;
      item.sourceID[2] = 0;
      item.destinationID[0] = 0;
      item.destinationID[1] = 0;
      item.destinationID[2] = 0;

      //      strlcpy(item.name, "", sizeof(item.name));
      item.remType = RemoteTypes::UNSETTYPE;
      item.bidirectional = false;
      item.lastCommand = IthoUnknown;
      item.timestamp = (time_t)0;
      item.co2 = 0xEFFF;
      item.temp = 0xEFFF;
      item.hum = 0xEFFF;
      item.dewpoint = 0xEFFF;
      item.battery = 0xEFFF;
      item.setpoint = 0xEFFF;
      item.setpointCool = 0xEFFF;
      item.spiderFlags = 0xEF;
      item.demand = 0xFF;
      item.ventDemand = 0xFF;
      item.ventZone = 0xFF;
      item.ventFlags = 0xFF;
      item.thermostat = false;
      item.setpointCmd = 0xEFFF;
      memset(item.controllerID, 0, 3);
      item.zone = 0xFF;
      ithoRF.count--;
      return true;
    }
  }

  return false; // not found
}

bool IthoCC1101::removeRFDevice(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;
  ithoRF.device[remote_index].sourceID[0] = 0;
  ithoRF.device[remote_index].sourceID[1] = 0;
  ithoRF.device[remote_index].sourceID[2] = 0;
  ithoRF.device[remote_index].destinationID[0] = 0;
  ithoRF.device[remote_index].destinationID[1] = 0;
  ithoRF.device[remote_index].destinationID[2] = 0;
  ithoRF.device[remote_index].remType = RemoteTypes::UNSETTYPE;
  ithoRF.device[remote_index].bidirectional = false;
  ithoRF.device[remote_index].lastCommand = IthoUnknown;
  ithoRF.device[remote_index].timestamp = (time_t)0;
  ithoRF.device[remote_index].co2 = 0xEFFF;
  ithoRF.device[remote_index].temp = 0xEFFF;
  ithoRF.device[remote_index].hum = 0xEFFF;
  ithoRF.device[remote_index].dewpoint = 0xEFFF;
  ithoRF.device[remote_index].battery = 0xEFFF;
  ithoRF.device[remote_index].setpoint = 0xEFFF;
  ithoRF.device[remote_index].setpointCool = 0xEFFF;
  ithoRF.device[remote_index].spiderFlags = 0xEF;
  ithoRF.device[remote_index].demand = 0xFF;
  ithoRF.device[remote_index].ventDemand = 0xFF;
  ithoRF.device[remote_index].ventZone = 0xFF;
  ithoRF.device[remote_index].ventFlags = 0xFF;
  ithoRF.device[remote_index].thermostat = false;
  ithoRF.device[remote_index].setpointCmd = 0xEFFF;
  memset(ithoRF.device[remote_index].controllerID, 0, 3);
  ithoRF.device[remote_index].zone = 0xFF;

  return true;
}

bool IthoCC1101::checkRFDevice(uint8_t byte0, uint8_t byte1, uint8_t byte2)
{
  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      return true;
    }
  }
  return false;
}
void IthoCC1101::setRFDeviceBidirectional(uint8_t remote_index, bool bidirectional)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return;

  ithoRF.device[remote_index].bidirectional = bidirectional;
}
bool IthoCC1101::getRFDeviceBidirectional(uint8_t remote_index)
{
  if (remote_index > MAX_NUM_OF_REMOTES - 1)
    return false;

  return ithoRF.device[remote_index].bidirectional;
}
bool IthoCC1101::getRFDeviceBidirectionalByID(uint8_t byte0, uint8_t byte1, uint8_t byte2)
{
  int8_t remote_index = getRemoteIndexByID(byte0, byte1, byte2);

  if (remote_index >= 0)
  {
    return ithoRF.device[remote_index].bidirectional;
  }
  return false;
}

int8_t IthoCC1101::getRemoteIndexByID(uint8_t byte0, uint8_t byte1, uint8_t byte2)
{
  int8_t index = 0;
  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      return index;
    }
    index++;
  }
  return -1;
}

void IthoCC1101::handleBind(IthoPacket *packetPtr)
{
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  // Binding accept (W-type 1FC9) sent by the target fan in response to our join offer:
  //   W --- <fan> <us> --:------ 1FC9 006 00 <opcode> <fanID>
  // Confirm it for whichever of our remotes the accept is addressed to (deviceId1 ==
  // that remote's source ID). Matching by source ID rather than only the bind-initiator
  // timer means re-binds and slow (power-cycle) pairings still get confirmed.
  uint8_t msgType = (packetPtr->header >> 4) & 0x3;
  if (msgType == MESSAGE_TYPE_W_MASK)
  {
    int8_t bindIdx = -1;
    for (uint8_t i = 0; i < MAX_NUM_OF_REMOTES; i++)
    {
      const uint8_t *s = ithoRF.device[i].sourceID;
      if (s[0] == 0 && s[1] == 0 && s[2] == 0)
        continue; // skip empty / default-source slots
      uint32_t sid = ((uint32_t)s[0] << 16) | ((uint32_t)s[1] << 8) | (uint32_t)s[2];
      if (packetPtr->deviceId1 == sid)
      {
        bindIdx = i;
        break;
      }
    }
    // Remotes that transmit with the firmware default ID only match while a bind is active.
    if (bindIdx < 0 && bindInitiatorActive)
    {
      uint32_t did = ((uint32_t)defaultID[0] << 16) | ((uint32_t)defaultID[1] << 8) | (uint32_t)defaultID[2];
      if (packetPtr->deviceId1 == did)
        bindIdx = bindInitiatorRemIndex;
    }
    if (bindIdx >= 0)
    {
      packetPtr->command = IthoBindAccept;
      packetPtr->remType = RemoteTypes::UNSETTYPE;
      bindInitiatorActive = false;
      bindInitiatorRemIndex = bindIdx;

      for (auto &item : ithoRF.device)
      {
        if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
        {
          item.lastCommand = packetPtr->command;
          return;
        }
      }
      return;
    }
  }

  // Check for I-type 1FC9 with len=1, payload=0x00 (bind confirm from remote after our join reply)
  if (msgType == MESSAGE_TYPE_I_MASK && packetPtr->len == 1 && packetPtr->dataDecoded[packetPtr->payloadPos] == 0x00)
  {
    uint32_t ourId = ((uint32_t)defaultID[0] << 16) | ((uint32_t)defaultID[1] << 8) | (uint32_t)defaultID[2];
    if (packetPtr->deviceId1 == ourId)
    {
      packetPtr->command = IthoBindConfirm;

      for (auto &item : ithoRF.device)
      {
        if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
        {
          item.lastCommand = packetPtr->command;
          return;
        }
      }
      return;
    }
  }

  // Itho Spider heating joins (checked before the ventilation templates). The controller join (home icon)
  // offers 22C9 and is accepted with 00 01FF <id>; the relay join (3150/0008) needs an accept we do not know.
  const spider::JoinKind spiderJoin = (msgType == MESSAGE_TYPE_I_MASK && packetPtr->error == 0)
                                          ? spider::heatingJoinKind(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len)
                                          : spider::JoinKind::None;
  if (spiderJoin == spider::JoinKind::Relay)
  {
    // Heater bind (0008/3150, accepted by the heater with 00 3EF0). Not ours to answer: use Spider discovery.
    N_LOG("RF: Spider %02X:%02X:%02X heater join seen, not answered (use Spider discovery)", byte0, byte1, byte2);
    return;
  }
  if (spiderJoin == spider::JoinKind::Controller)
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTSPIDER;
    packetPtr->spiderHeatingJoin = true;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTSPIDER, true);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageLeaveCommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTLeaveCommandBytes))
  {
    packetPtr->command = IthoLeave;
    if (bindAllowed)
    {
      removeRFDevice(byte0, byte1, byte2);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageCVERFTJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTCVE;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTCVE);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageAUTORFTJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTAUTO;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTAUTO);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageAUTORFTNJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTAUTON;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTAUTON, true);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageDFJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::DEMANDFLOW;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::DEMANDFLOW);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageCO2JoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTCO2;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTCO2, true);
    }
    // TODO: handle join handshake
  }
  else if (checkIthoCommand(packetPtr, ithoMessageRVJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTRV;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTRV, true);
    }
    // TODO: handle join handshake
  }
  else if (checkIthoCommand(packetPtr, ithoMessagePIRJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTPIR;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTPIR);
    }
  }
  else if (checkIthoCommand(packetPtr, ithoMessageSpiderJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::RFTSPIDER;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::RFTSPIDER, true);
    }
  }
  else if (checkIthoCommand(packetPtr, orconMessageJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::ORCON15LF01;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::ORCON15LF01, true);
    }
  }
  else if (checkIthoCommand(packetPtr, orconCO2MessageJoinCommandBytes))
  {
    packetPtr->command = IthoJoin;
    packetPtr->remType = RemoteTypes::ORCONCO2;
    if (bindAllowed)
    {
      addRFDevice(byte0, byte1, byte2, RemoteTypes::ORCONCO2, true);
    }
  }

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.lastCommand = packetPtr->command;
      return;
    }
  }
}

void IthoCC1101::handleLevel(IthoPacket *packetPtr)
{
  RemoteTypes remtype = RemoteTypes::UNSETTYPE;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!allowAll)
  {
    if (!checkRFDevice(byte0, byte1, byte2))
    {
      if (checkIthoCommand(packetPtr, ithoMessageSpiderLowCommandBytes)) // makes it possible to treat unknown spider remote cmd low as join in user code, todo: implement better solution
      {
        packetPtr->command = IthoLow;
        packetPtr->remType = RemoteTypes::RFTSPIDER;
      }
      return;
    }
  }
  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      remtype = item.remType;
    }
  }

  if (remtype == RemoteTypes::ORCON15LF01 || remtype == RemoteTypes::ORCONCO2)
  {
    if (checkIthoCommand(packetPtr, orconMessageAwayCommandBytes))
    {
      packetPtr->command = IthoAway;
    }
    else if (checkIthoCommand(packetPtr, orconMessageAutoCommandBytes))
    {
      packetPtr->command = IthoAuto;
    }
    else if (checkIthoCommand(packetPtr, orconMessageButton1CommandBytes))
    {
      packetPtr->command = IthoLow;
    }
    else if (checkIthoCommand(packetPtr, orconMessageButton2CommandBytes))
    {
      packetPtr->command = IthoMedium;
    }
    else if (checkIthoCommand(packetPtr, orconMessageButton3CommandBytes))
    {
      packetPtr->command = IthoHigh;
    }
  }
  else
  {
    if (checkIthoCommand(packetPtr, ithoMessageLowCommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTLowCommandBytes) || checkIthoCommand(packetPtr, ithoMessageDFLowCommandBytes))
    {
      packetPtr->command = IthoLow;
    }
    if (checkIthoCommand(packetPtr, ithoMessageSpiderLowCommandBytes))
    {
      packetPtr->command = IthoLow;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageMediumCommandBytes) || checkIthoCommand(packetPtr, ithoMessageRV_CO2MediumCommandBytes))
    {
      packetPtr->command = IthoMedium;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageHighCommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTHighCommandBytes) || checkIthoCommand(packetPtr, ithoMessageDFHighCommandBytes))
    {
      packetPtr->command = IthoHigh;
    }
    if (checkIthoCommand(packetPtr, ithoMessageSpiderHighCommandBytes))
    {
      packetPtr->command = IthoHigh;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageAwayCommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTAwayCommandBytes))
    {
      packetPtr->command = IthoAway;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageRV_CO2AutoCommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTAutoCommandBytes))
    {
      packetPtr->command = IthoAuto;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageRV_CO2AutoNightCommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTAutoNightCommandBytes))
    {
      packetPtr->command = IthoAutoNight;
    }
  }

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.lastCommand = packetPtr->command;
      item.timestamp = now;
      return;
    }
  }
}

void IthoCC1101::handleTimer(IthoPacket *packetPtr)
{
  RemoteTypes remtype = RemoteTypes::UNSETTYPE;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!allowAll)
  {
    if (!checkRFDevice(byte0, byte1, byte2))
      return;
  }
  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      remtype = item.remType;
    }
  }
  if (remtype == RemoteTypes::ORCONCO2)
  {
    // the CO2 sensor's buttons are timed 22F3 frames, the mode byte tells which button
    packetPtr->command = orconCO2TimerToCommand(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len);
  }
  else if (remtype == RemoteTypes::ORCON15LF01)
  {
    if (checkIthoCommand(packetPtr, orconMessageTimer1CommandBytes))
    {
      packetPtr->command = IthoTimer1;
    }
    else if (checkIthoCommand(packetPtr, orconMessageTimer2CommandBytes))
    {
      packetPtr->command = IthoTimer2;
    }
    else if (checkIthoCommand(packetPtr, orconMessageTimer3CommandBytes))
    {
      packetPtr->command = IthoTimer3;
    }
  }
  else
  {
    if (checkIthoCommand(packetPtr, ithoMessageTimer1CommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTTimer1CommandBytes) || checkIthoCommand(packetPtr, ithoMessageRV_CO2Timer1CommandBytes) || checkIthoCommand(packetPtr, ithoMessageDFTimer1CommandBytes))
    {
      packetPtr->command = IthoTimer1;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageTimer2CommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTTimer2CommandBytes) || checkIthoCommand(packetPtr, ithoMessageRV_CO2Timer2CommandBytes) || checkIthoCommand(packetPtr, ithoMessageDFTimer2CommandBytes))
    {
      packetPtr->command = IthoTimer2;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageTimer3CommandBytes) || checkIthoCommand(packetPtr, ithoMessageAUTORFTTimer3CommandBytes) || checkIthoCommand(packetPtr, ithoMessageRV_CO2Timer3CommandBytes) || checkIthoCommand(packetPtr, ithoMessageDFTimer3CommandBytes))
    {
      packetPtr->command = IthoTimer3;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageDFCook30CommandBytes))
    {
      packetPtr->command = IthoCook30;
    }
    else if (checkIthoCommand(packetPtr, ithoMessageDFCook60CommandBytes))
    {
      packetPtr->command = IthoCook60;
    }
  }

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.lastCommand = packetPtr->command;
      item.timestamp = now;
      return;
    }
  }
}

void IthoCC1101::handle31D9(IthoPacket *packetPtr)
{
  const uint32_t tempID = ithoStatusSourceId(packetPtr->deviceId0, packetPtr->deviceId2);
  if (tempID == 0)
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  // Capture RF status data from all sources (before registered-device check)
  if (packetPtr->len > 1 && rf31D9Callback)
    rf31D9Callback(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len, byte0, byte1, byte2);

  if (!checkRFDevice(byte0, byte1, byte2))
  {
    return;
  }

  packetPtr->command = Itho31D9;

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.lastCommand = packetPtr->command;
      item.timestamp = now;
      return;
    }
  }
}

void IthoCC1101::handle31DA(IthoPacket *packetPtr)
{
  const uint32_t tempID = ithoStatusSourceId(packetPtr->deviceId0, packetPtr->deviceId2);
  if (tempID == 0)
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  // Capture RF status data from all sources (before registered-device check)
  if (packetPtr->len > 1 && rf31DACallback)
    rf31DACallback(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len, byte0, byte1, byte2);

  if (!checkRFDevice(byte0, byte1, byte2))
  {
    return;
  }

  packetPtr->command = Itho31DA;

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      // item.destinationID[0] = (packetPtr->deviceId1 >> 16) & 0xFF;
      // item.destinationID[1] = (packetPtr->deviceId1) >> 8 & 0xFF;
      // item.destinationID[2] = (packetPtr->deviceId1) & 0xFF;
      item.lastCommand = packetPtr->command;
      item.timestamp = now;
      return;
    }
  }
}

// RP 2401 of a kWh meter (reply to our poll or push to its WPU). The 13 byte length separates it from other
// 2401 traffic; the callback decides by device type and configured ids.
void IthoCC1101::handleKwhMeter(IthoPacket *packetPtr)
{
  const uint8_t verb = (packetPtr->header >> 4) & 0x3; // 0 RQ, 1 I, 2 W, 3 RP
  if (verb != 3 && verb != 1)
    return;
  if (packetPtr->deviceId0 == 0 || packetPtr->len != rfkwh::PAYLOAD_LEN)
    return;
  const uint8_t byte0 = packetPtr->deviceId0 >> 16 & 0xFF;
  const uint8_t byte1 = packetPtr->deviceId0 >> 8 & 0xFF;
  const uint8_t byte2 = packetPtr->deviceId0 & 0xFF;
  if (rfKwhCallback)
    rfKwhCallback(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len, byte0, byte1, byte2);
}

void IthoCC1101::handle10D0(IthoPacket *packetPtr)
{
  const uint32_t tempID = ithoStatusSourceId(packetPtr->deviceId0, packetPtr->deviceId2);
  if (tempID == 0)
    return;

  if (packetPtr->len >= 4 && rf10D0Callback)
    rf10D0Callback(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len, tempID >> 16 & 0xFF, tempID >> 8 & 0xFF, tempID & 0xFF);
}

void IthoCC1101::handleRemotestatus(IthoPacket *packetPtr)
{
  /*
     message length: 4
     message opcode: 0x31E0
     byte[0]    : zone
     byte[1]    : unknown (0x00)
     byte[2]    : ventilation demand, 0-200 (0.5 %)
     byte[3]    : flags

  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      // 4 bytes (Itho RFT CO2/RV) or 8 bytes (Orcon CO2 sensor: zone 0 block, then a constant zone 1 block)
      if (packetPtr->len == 4 || packetPtr->len == 8)
      {
        item.timestamp = now;
        const uint8_t v = packetPtr->dataDecoded[packetPtr->payloadPos + 2];
        if (v <= 200)
        {
          const uint8_t z = packetPtr->dataDecoded[packetPtr->payloadPos + 0];
          const uint8_t f = packetPtr->dataDecoded[packetPtr->payloadPos + 3];
          if (v != item.ventDemand || z != item.ventZone || f != item.ventFlags)
            remoteStatusChanged = true;
          item.ventDemand = v;
          item.ventZone = z;
          item.ventFlags = f;
        }
      }
      return;
    }
  }
}
void IthoCC1101::handleTemphum(IthoPacket *packetPtr)
{
  /*
     message length: 6
     message opcode: 0x12A0
     byte[0]    : unknown
     byte[1]    : humidity
     bytes[2:3] : temperature
     bytes[4:5] : dewpoint temperature

  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;
  int32_t tempHum = packetPtr->dataDecoded[packetPtr->payloadPos + 1];
  int32_t tempTemp = packetPtr->dataDecoded[packetPtr->payloadPos + 2] << 8 | packetPtr->dataDecoded[packetPtr->payloadPos + 3];
  int32_t tempDewp = packetPtr->dataDecoded[packetPtr->payloadPos + 4] << 8 | packetPtr->dataDecoded[packetPtr->payloadPos + 5];

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.timestamp = now;
      item.temp = tempTemp;
      item.hum = tempHum;
      item.dewpoint = tempDewp;
      return;
    }
  }
}

void IthoCC1101::handleCo2(IthoPacket *packetPtr)
{
  /*
     message length: 3
     message opcode: 0x1298
     byte[0]    : unknown
     bytes[1:2] : CO2 level

  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;
  int32_t tempVal = packetPtr->dataDecoded[packetPtr->payloadPos + 1] << 8 | packetPtr->dataDecoded[packetPtr->payloadPos + 2];

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.timestamp = now;
      item.co2 = tempVal;
      return;
    }
  }
}
void IthoCC1101::handleBattery(IthoPacket *packetPtr)
{
  /*
     message length: 3
     message opcode: 0x1060
     byte[0]  : zone_id
     byte[1]  : battery level percentage (0xFF = no percentage present)
     byte[2]  : battery state (0x01 OK, 0x00 LOW)

  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;
  int32_t tempVal = 10;
  if (packetPtr->dataDecoded[packetPtr->payloadPos + 1] == 0xFF)
  {
    if (packetPtr->dataDecoded[packetPtr->payloadPos + 2] == 0x01)
      tempVal = 100;
  }
  else
  {
    tempVal = (int32_t)packetPtr->dataDecoded[packetPtr->payloadPos + 1] / 2;
  }

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.timestamp = now;
      item.battery = tempVal;
      return;
    }
  }
}

void IthoCC1101::handlePIR(IthoPacket *packetPtr)
{
  /*
     message length: 3
     message opcode: 0x2E10
     byte[0]    : unknown
     byte[1]    : movement (1) / no movement (0)
     byte[2]    : unknown

  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;
  int32_t tempVal = packetPtr->dataDecoded[packetPtr->payloadPos + 1];

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.timestamp = now;
      item.pir = tempVal;
      return;
    }
  }
}

void IthoCC1101::handleZoneTemp(IthoPacket *packetPtr)
{
  /*
     message length: 3
     message opcode: 0x30C9
     byte[0]    : zone
     byte[1:2]  : temperature
  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;
  // int32_t tempZone = packetPtr->dataDecoded[packetPtr->payloadPos + 0];
  int32_t tempTemp = packetPtr->dataDecoded[packetPtr->payloadPos + 1] << 8 | packetPtr->dataDecoded[packetPtr->payloadPos + 2];

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      if (item.temp != tempTemp)
        remoteStatusChanged = true;
      item.timestamp = now;
      item.temp = tempTemp;
      return;
    }
  }
}

void IthoCC1101::handleZoneSetpoint(IthoPacket *packetPtr)
{
  /*
     message length: 6
     message opcode: 0x22C9
     byte[0]    : zone
     byte[1:2]  : setpoint
     byte[1:2]  : setpoint 2 (seems 2 degrees above setpoint but never lower than 20C)
  */
  if (packetPtr->error > 0)
    return;
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
    tempID = packetPtr->deviceId0;
  else if (packetPtr->deviceId2 != 0)
    tempID = packetPtr->deviceId2;
  else
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  int32_t tempSetpoint = packetPtr->dataDecoded[packetPtr->payloadPos + 1] << 8 | packetPtr->dataDecoded[packetPtr->payloadPos + 2];

  time_t now;
  time(&now);

  if (ithoRFDevice *dev = findZoneDevice(tempID, packetPtr->dataDecoded[packetPtr->payloadPos + 0]))
  { // zone controller (AutoTemp) confirming a zone's setpoint: belongs to that zone's Spider
    if (dev->setpoint != tempSetpoint)
      remoteStatusChanged = true;
    dev->timestamp = now;
    dev->setpoint = tempSetpoint;
    return;
  }
  if (!checkRFDevice(byte0, byte1, byte2))
    return;

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      if (item.setpoint != tempSetpoint)
        remoteStatusChanged = true;
      item.timestamp = now;
      item.setpoint = tempSetpoint;
      // W 22C9 from a Spider bound to us (gateway): answer with I 22C9 from TaskCC1101, else it repeats the W
      const bool hasCtl = item.controllerID[0] != 0 || item.controllerID[1] != 0 || item.controllerID[2] != 0;
      if (item.thermostat && !hasCtl && item.zone == spider::ZONE_NONE && ((packetPtr->header >> 4) & 0x3) == MESSAGE_TYPE_W_MASK)
      {
        uint8_t me[3];
        ownID(item, me);
        if (packetPtr->deviceId1 == ((uint32_t)me[0] << 16 | (uint32_t)me[1] << 8 | me[2]))
        {
          spiderEchoID[0] = byte0;
          spiderEchoID[1] = byte1;
          spiderEchoID[2] = byte2;
          spiderEchoSetpoint = tempSetpoint;
          spiderEchoPending = true;
        }
      }
      return;
    }
  }
}

void IthoCC1101::handleSystemMode(IthoPacket *packetPtr)
{
  /*
     message length: 8 (W from a Spider to its controller, after each poll and dial change)
     message opcode: 0x22D0
     byte[0]    : index
     byte[1]    : flags (04 and 14 seen in user logs)
  */
  if (packetPtr->error > 0 || packetPtr->len < 2 || ((packetPtr->header >> 4) & 0x3) != MESSAGE_TYPE_W_MASK)
    return;
  const uint32_t src = packetPtr->deviceId0;
  const uint8_t id[3]{(uint8_t)(src >> 16), (uint8_t)(src >> 8), (uint8_t)src};
  const ithoRFDevice *dev = findRFDevice(id);
  if (!dev || !dev->thermostat || dev->zone != spider::ZONE_NONE)
    return;
  const bool hasCtl = dev->controllerID[0] != 0 || dev->controllerID[1] != 0 || dev->controllerID[2] != 0;
  uint8_t me[3];
  ownID(*dev, me);
  if (hasCtl || packetPtr->deviceId1 != ((uint32_t)me[0] << 16 | (uint32_t)me[1] << 8 | me[2]))
    return; // only a Spider bound to us (gateway)
  spiderModeID[0] = id[0];
  spiderModeID[1] = id[1];
  spiderModeID[2] = id[2];
  spiderModeIndex = packetPtr->dataDecoded[packetPtr->payloadPos + 0];
  spiderModeFlags = packetPtr->dataDecoded[packetPtr->payloadPos + 1];
  spiderModePending = true;
}

void IthoCC1101::handleSpiderStatus(IthoPacket *packetPtr)
{
  /*
     message length: 26
     message opcode: 0x01FF (Itho Spider thermostat status, sent by the Spider as RQ/I)
     byte[2]    : room temperature, 0.5 C units (0x80 = none)
     byte[3]    : heating setpoint, 0.5 C units
     byte[4]    : second (cooling) setpoint, 0.5 C units
     byte[5]    : flags, bit 6 schedule active, bit 5 adjusted on the device
  */
  if (packetPtr->error > 0) // Spider frames are often corrupted; never act on a bad checksum
    return;
  spider::Status st{};
  if (!spider::decodeStatus(&packetPtr->dataDecoded[packetPtr->payloadPos], packetPtr->len, st))
    return;
  uint32_t tempID = packetPtr->deviceId0 != 0 ? packetPtr->deviceId0 : packetPtr->deviceId2;
  if (tempID == 0)
    return;

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
    return;

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      const int32_t temp = st.roomTemp != spider::TEMP_NONE ? spider::halfToCenti(st.roomTemp) : item.temp;
      const int32_t sp = spider::halfToCenti(st.heatSetpoint);
      const int32_t spc = spider::halfToCenti(st.coolSetpoint);
      if (temp != item.temp || sp != item.setpoint || spc != item.setpointCool || st.flags != item.spiderFlags)
        remoteStatusChanged = true;
      item.timestamp = now;
      item.temp = temp;
      item.setpoint = sp;
      item.setpointCool = spc;
      item.spiderFlags = st.flags;
      // Bound Spider asking its controller (us) for the setpoint: answer from TaskCC1101 right away
      if (item.thermostat && item.zone == spider::ZONE_NONE && ((packetPtr->header >> 4) & 0x3) == MESSAGE_TYPE_RQ_MASK)
      {
        uint8_t me[3];
        ownID(item, me);
        if (packetPtr->deviceId1 == ((uint32_t)me[0] << 16 | (uint32_t)me[1] << 8 | me[2]))
        {
          spiderReplyID[0] = byte0;
          spiderReplyID[1] = byte1;
          spiderReplyID[2] = byte2;
          spiderReplyPending = true;
        }
      }
      return;
    }
  }
}

void IthoCC1101::handleRelayDemand(IthoPacket *packetPtr)
{
  /*
     message length: 2
     message opcode: 0x0008 (relay demand, broadcast by e.g. the Itho Spider thermostat)
     byte[0]    : domain
     byte[1]    : demand, 0-200 (0.5 %)
  */
  if (packetPtr->error > 0 || packetPtr->len != 2)
    return;
  const uint32_t src = packetPtr->deviceId0 != 0 ? packetPtr->deviceId0 : packetPtr->deviceId2;
  const uint8_t id[3]{(uint8_t)(src >> 16), (uint8_t)(src >> 8), (uint8_t)src};
  ithoRFDevice *dev = findZoneDevice(src, packetPtr->dataDecoded[packetPtr->payloadPos + 0]); // zone controller: [zone, demand]
  if (!dev)
    dev = findRFDevice(id);
  if (!dev)
    return;
  const uint8_t v = packetPtr->dataDecoded[packetPtr->payloadPos + 1];
  if (v > 200)
    return;
  if (v != dev->demand)
    remoteStatusChanged = true;
  dev->demand = v;
  time(&dev->timestamp);
}

// Spider on zone `zone` of zone controller `ctl` (AutoTemp), whose broadcasts carry only the controller's id
ithoRFDevice *IthoCC1101::findZoneDevice(uint32_t ctl, uint8_t zone)
{
  if (ctl == 0 || zone == spider::ZONE_NONE)
    return nullptr;
  for (auto &item : ithoRF.device)
  {
    if (item.zone == zone && ((uint32_t)item.controllerID[0] << 16 | (uint32_t)item.controllerID[1] << 8 | item.controllerID[2]) == ctl)
      return &item;
  }
  return nullptr;
}

ithoRFDevice *IthoCC1101::findRFDevice(const uint8_t id[3])
{
  if (id[0] == 0 && id[1] == 0 && id[2] == 0)
    return nullptr;
  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == id[0] && item.destinationID[1] == id[1] && item.destinationID[2] == id[2])
      return &item;
  }
  return nullptr;
}

// Id we use towards the Spider: the learned controller (its heater, spoofed) if set, else our own
void IthoCC1101::ownID(const ithoRFDevice &dev, uint8_t out[3]) const
{
  const bool hasCtl = dev.controllerID[0] != 0 || dev.controllerID[1] != 0 || dev.controllerID[2] != 0;
  const bool hasSource = dev.sourceID[0] != 0 || dev.sourceID[1] != 0 || dev.sourceID[2] != 0;
  for (int i = 0; i < 3; i++)
    out[i] = hasCtl ? dev.controllerID[i] : (hasSource ? dev.sourceID[i] : defaultID[i]);
}

bool IthoCC1101::setThermostat(const uint8_t id[3], bool on, int32_t setpointCmd, const uint8_t ctl[3], uint8_t zone)
{
  ithoRFDevice *dev = findRFDevice(id);
  if (!dev)
    return false;
  dev->thermostat = on;
  dev->setpointCmd = on ? setpointCmd : 0xEFFF;
  for (int i = 0; i < 3; i++)
    dev->controllerID[i] = (on && ctl) ? ctl[i] : 0;
  dev->zone = (on && ctl) ? zone : spider::ZONE_NONE;
  return true;
}

bool IthoCC1101::setThermostatSetpoint(const uint8_t id[3], int32_t setpointCmd)
{
  ithoRFDevice *dev = findRFDevice(id);
  if (!dev || !dev->thermostat)
    return false;
  dev->setpointCmd = spider::clampSetpoint(setpointCmd);
  return true;
}

bool IthoCC1101::consumeSpiderReply(uint8_t id[3])
{
  if (!spiderReplyPending)
    return false;
  spiderReplyPending = false;
  id[0] = spiderReplyID[0];
  id[1] = spiderReplyID[1];
  id[2] = spiderReplyID[2];
  return true;
}

bool IthoCC1101::consumeSpiderEcho(uint8_t id[3], int32_t &setpointCenti)
{
  if (!spiderEchoPending)
    return false;
  spiderEchoPending = false;
  id[0] = spiderEchoID[0];
  id[1] = spiderEchoID[1];
  id[2] = spiderEchoID[2];
  setpointCenti = spiderEchoSetpoint;
  return true;
}

bool IthoCC1101::consumeSpiderModeAck(uint8_t id[3], uint8_t &index, uint8_t &flags)
{
  if (!spiderModePending)
    return false;
  spiderModePending = false;
  id[0] = spiderModeID[0];
  id[1] = spiderModeID[1];
  id[2] = spiderModeID[2];
  index = spiderModeIndex;
  flags = spiderModeFlags;
  return true;
}

// Addressed controller -> Spider message: addr0 = our id, addr1 = the Spider
void IthoCC1101::sendToSpider(const uint8_t id[3], uint8_t header, const uint8_t *command)
{
  const ithoRFDevice *dev = findRFDevice(id);
  if (!dev)
    return;
  uint8_t me[3];
  ownID(*dev, me);
  sendToSpiderAs(me, id, header, command);
}

void IthoCC1101::sendToSpiderAs(const uint8_t from[3], const uint8_t id[3], uint8_t header, const uint8_t *command)
{
  RFmessage message;
  message.header = header;
  message.deviceid0[0] = from[0];
  message.deviceid0[1] = from[1];
  message.deviceid0[2] = from[2];
  message.deviceid1[0] = id[0];
  message.deviceid1[1] = id[1];
  message.deviceid1[2] = id[2];
  message.command = command;
  sendRFMessage(&message);
  D_LOG("RF: Spider TX hdr %02X %02X%02X len %u from %02X:%02X:%02X to %02X:%02X:%02X", header, command[0], command[1], command[2],
        message.deviceid0[0], message.deviceid0[1], message.deviceid0[2], id[0], id[1], id[2]);
}

void IthoCC1101::sendSpiderBindAccept(const uint8_t id[3])
{
  const ithoRFDevice *dev = findRFDevice(id);
  if (!dev)
    return;
  uint8_t me[3];
  ownID(*dev, me);
  uint8_t cmd[3 + spider::BIND_ENTRY_LEN + 1]{0x1F, 0xC9, spider::BIND_ENTRY_LEN};
  spider::buildBindAccept(&cmd[3], me);
  sendToSpider(id, HEADER_JOIN_REPLY, cmd);
}

// RP 01FF (answer to the Spider's RQ) or W 01FF (push); setpoint is the commanded one (useCmd), else the Spider's own
void IthoCC1101::sendSpiderStatus(const uint8_t id[3], bool reply, bool useCmd)
{
  const ithoRFDevice *dev = findRFDevice(id);
  if (!dev)
    return;
  const int32_t sp = useCmd && dev->setpointCmd != 0xEFFF ? dev->setpointCmd : dev->setpoint;
  if (sp == 0xEFFF)
    return; // nothing known yet: do not answer with a made-up setpoint
  uint8_t cmd[3 + spider::STATUS_LEN + 1]{0x01, 0xFF, spider::STATUS_LEN};
  spider::buildControllerStatus(&cmd[3], sp);
  sendToSpider(id, reply ? HEADER_RP_BIDIRECTIONAL : HEADER_JOIN_REPLY, cmd);
}

// RQ 01FF: the Spider answers with RP 01FF holding room temp, setpoint and flags (one frame, decoded as usual)
void IthoCC1101::sendSpiderRequest(const uint8_t id[3])
{
  static const uint8_t cmd[5]{0x01, 0xFF, 0x01, 0x00, 0x00};
  sendToSpider(id, HEADER_RQ_BIDIRECTIONAL, cmd);
}

// W 22C9 [zone][setpoint][setpoint + 1 C][01] as the Spider to its zone controller, like a dial change on the Spider
void IthoCC1101::sendSpiderZoneSetpoint(const uint8_t id[3])
{
  const ithoRFDevice *dev = findRFDevice(id);
  if (!dev || dev->zone == spider::ZONE_NONE || dev->setpointCmd == 0xEFFF)
    return;
  uint8_t cmd[3 + spider::ZONE_SETPOINT_ECHO_LEN + 1]{0x22, 0xC9, spider::ZONE_SETPOINT_ECHO_LEN};
  spider::buildZoneSetpointChange(&cmd[3], dev->zone, dev->setpointCmd);
  sendToSpiderAs(id, dev->controllerID, HEADER_JOIN_REPLY, cmd);
}

void IthoCC1101::sendSpiderProbe(const uint8_t id[3], const uint8_t ctl[3])
{
  static const uint8_t cmd[5]{0x01, 0xFF, 0x01, 0x00, 0x00};
  sendToSpiderAs(ctl, id, HEADER_RQ_BIDIRECTIONAL, cmd);
}

void IthoCC1101::sendSpiderZoneEcho(const uint8_t id[3], int32_t setpointCenti)
{
  uint8_t cmd[3 + spider::ZONE_SETPOINT_ECHO_LEN + 1]{0x22, 0xC9, spider::ZONE_SETPOINT_ECHO_LEN};
  spider::buildZoneSetpointEcho(&cmd[3], setpointCenti);
  sendToSpider(id, HEADER_RFT_BIDIRECTIONAL, cmd);
}

void IthoCC1101::sendSpiderModeAck(const uint8_t id[3], uint8_t index, uint8_t flags)
{
  uint8_t cmd[3 + spider::SYSTEM_MODE_ACK_LEN + 1]{0x22, 0xD0, spider::SYSTEM_MODE_ACK_LEN};
  spider::buildSystemModeAck(&cmd[3], index, flags);
  sendToSpider(id, HEADER_RFT_BIDIRECTIONAL, cmd);
}

void IthoCC1101::handleDeviceInfo(IthoPacket *packetPtr)
{
  uint32_t tempID = 0;
  if (packetPtr->deviceId0 != 0)
  {
    tempID = packetPtr->deviceId0;
  }
  else if (packetPtr->deviceId2 != 0)
  {
    tempID = packetPtr->deviceId2;
  }
  else
  {
    return;
  }

  uint8_t byte0 = tempID >> 16 & 0xFF;
  uint8_t byte1 = tempID >> 8 & 0xFF;
  uint8_t byte2 = tempID & 0xFF;

  if (!checkRFDevice(byte0, byte1, byte2))
  {
    return;
  }

  packetPtr->command = IthoDeviceInfo;

  time_t now;
  time(&now);

  for (auto &item : ithoRF.device)
  {
    if (item.destinationID[0] == byte0 && item.destinationID[1] == byte1 && item.destinationID[2] == byte2)
    {
      item.lastCommand = packetPtr->command;
      item.timestamp = now;
      return;
    }
  }
}

const IthoCC1101::remote_command_char IthoCC1101::remote_command_msg_table[]{
    {IthoUnknown, "IthoUnknown"},
    {IthoJoin, "IthoJoin"},
    {IthoLeave, "IthoLeave"},
    {IthoAway, "IthoAway"},
    {IthoLow, "IthoLow"},
    {IthoMedium, "IthoMedium"},
    {IthoHigh, "IthoHigh"},
    {IthoFull, "IthoFull"},
    {IthoTimer1, "IthoTimer1"},
    {IthoTimer2, "IthoTimer2"},
    {IthoTimer3, "IthoTimer3"},
    {IthoAuto, "IthoAuto"},
    {IthoAutoNight, "IthoAutoNight"},
    {IthoCook30, "IthoCook30"},
    {IthoCook60, "IthoCook60"},
    {IthoTimerUser, "IthoTimerUser"},
    {IthoJoinReply, "IthoJoinReply"},
    {IthoPIRmotionOn, "IthoPIRmotionOn"},
    {IthoPIRmotionOff, "IthoPIRmotionOff"},
    {Itho31D9, "Itho31D9"},
    {Itho31DA, "Itho31DA"},
    {IthoDeviceInfo, "IthoDeviceInfo"},
    {IthoBindAccept, "IthoBindAccept"}};

const char *IthoCC1101::remote_unknown_msg = "CMD UNKNOWN ERROR";

const char *IthoCC1101::rem_cmd_to_name(IthoCommand code)
{
  size_t i;

  for (i = 0; i < sizeof(IthoCC1101::remote_command_msg_table) / sizeof(IthoCC1101::remote_command_msg_table[0]); ++i)
  {
    if (IthoCC1101::remote_command_msg_table[i].code == code)
    {
      return IthoCC1101::remote_command_msg_table[i].msg;
    }
  }
  return IthoCC1101::remote_unknown_msg;
}

