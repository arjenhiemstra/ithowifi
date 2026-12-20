# Bugfix Spec: RF receive stops at the end of the frame

Status: Active
Related issue:

## Symptom

Frames that follow another frame within about 40 ms are often missed, and some of them come through with a checksum error even at a strong signal. A typical case: a remote sends its command three times about 130 ms apart and the ventilation unit answers each one 11 to 44 ms later, so the add-on misses part of both.

Measured 2026-12-19 on an add-on with a straight wire antenna, against an RF gateway (evofw3 style) logging the same traffic, 30 minutes, frames of at least -85 dBm at the gateway, RF log level 3:

| Time since the previous frame | Received by the add-on |
|---|---|
| < 40 ms | 8 of 16 (50 %) |
| 40 to 80 ms | 24 of 26 (92 %) |
| 80 to 200 ms | 44 of 44 (100 %) |
| > 200 ms | 148 of 158 (94 %) |

## Root Cause

The receive mode of the newer RF protocol runs the CC1101 in infinite packet length mode (`initReceiveMessage()`, `PKTCTRL0 = 0x02`). On sync word detect `receivePacket()` calls `readData(pkt, MAX_RAW)` (`main/cc1101/CC1101.cpp`), which keeps reading until `MAX_RAW` (162) raw bytes are in, whatever the real frame length: in infinite mode the FIFO keeps filling with noise after the frame. 162 bytes at 38.4 kbaud take about 34 ms. Only then is the radio flushed and put back in RX, so a sync word that arrives during those 34 ms is read as noise of the previous frame. A short frame (a 31E0 of 19 decoded bytes is 48 raw bytes, 10 ms) leaves the radio deaf for about 24 ms after its end.

## Fix

The frame length follows from the first decoded bytes, the same way `parseMessage()` walks the frame: header (address fields and param bits), then opcode and the payload length byte, then payload and checksum. `rfframe::rawBytesNeeded()` (`main/cc1101/rf_frame_length.h`, dependency free) returns the number of raw bytes the frame needs once the header and length byte are in, and `readData()` stops at that count (plus a 2 byte margin). The radio is back in RX about 1 ms after the end of the frame.

A header with an unknown message type or a payload length above `MAX_PAYLOAD` ends the read at once: `parseMessage()` rejects such a frame anyway (error 1), and stopping early lets the radio catch the next real frame.

Legacy (old protocol) receive and sending are unchanged.

## Acceptance Criteria

- [x] Frames within 40 ms of the previous frame: received as often as frames further apart (same measurement as above)
- [x] No more frames with a checksum error at a strong signal (above -80 dBm)
- [x] Received frames decode byte for byte as before (native test: every header layout and payload length read back from the shortened read)
- [x] RF log level 3 still logs every frame, including frames with error 2
- [ ] Sending (remotes, 10D0 request, Spider) and legacy receive unchanged: code paths untouched, not yet verified on an add-on that sends

## Result

Same add-on (AutoTemp, straight wire antenna, unchanged position) and the same gateway, 2026-12-19:

| Time since the previous frame | Before (41 min, 3.3.2) | After (30 min, this fix) |
|---|---|---|
| < 40 ms | 29 of 75 (39 %) | 67 of 67 (100 %) |
| 40 to 80 ms | 82 of 85 (96 %) | 62 of 63 (98 %) |
| 80 to 200 ms | 143 of 145 (99 %) | 104 of 109 (95 %) |
| > 200 ms | 526 of 537 (98 %) | 373 of 376 (99 %) |
| Checksum errors above -80 dBm | 4 | 0 |

The five misses in the 80 to 200 ms row are all one neighbouring remote at -83 to -85 dBm at the gateway (about -96 dBm at the add-on): reception, not timing. Free heap after 30 minutes 108.7 kB (minimum 63.4 kB), in line with an unchanged 3.4.0-beta4 add-on.

## Architecture Impact

- Touches: hardware abstraction (CC1101 receive) only, no task, API, MQTT or config change. No ADR needed.

## Risks

- A frame whose length bytes are corrupted gets cut short. It would fail the checksum anyway; with the full read it fails the same way.
- Units that send a longer frame than the header says: not seen on Itho or Orcon traffic; the 2 byte margin covers the trailer.
- Faster re-arm means more frames per second reach `TaskCC1101` in busy RF areas. Each still goes through the same decode path.

## Test Requirements

- [x] Native unit test `test_native_rf_frame_length`: lengths for every header address mode and both param bits, partial frames, invalid type, payload length above `MAX_PAYLOAD`, roundtrip with `messageEncode` output
- [x] Live: the measurement above before and after, on the same add-on and antenna

## Rollback Strategy

Revert the commit: `readData()` without a length callback reads `MAX_RAW` bytes as before.

## Related Components

`main/cc1101/CC1101.cpp`, `main/cc1101/CC1101.h`, `main/cc1101/IthoCC1101.cpp`, `main/cc1101/rf_frame_length.h`, `test/test_native_rf_frame_length/`
