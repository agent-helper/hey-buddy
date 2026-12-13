# StickS3 first-cue diagnostics

M5Unified 0.3.0, commit `96576a1`, with the Hey Buddy PlatformIO toolchain. The isolated firmware plays two identical 1.2 kHz, 180 ms tones at volume 77 on channel 0, without BLE or Wi-Fi. The initial battery-powered test was heard as only the second tone.

## USB reset trace

Opening the serial port caused a USB reset (`rst:0x15`). This table is from the subsequent boot and cannot be correlated with the preceding battery-powered result. Both calls to `tone()` returned true. Counts are rising edges over approximately 4 ms on the existing I2S output pins. The amp column is M5PM1 register 0x11 bit 3. ES8311 columns are registers 0x0D, 0x12 and 0x13, shown in decimal.

| Tone | ms since call | GPIO17 BCLK | GPIO14 DATA | Amp | SYS | DAC | OUT |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 5 | 2854 | 0 | 1 | 1 | 0 | 16 |
| 1 | 30 | 2825 | 0 | 1 | 1 | 0 | 16 |
| 1 | 120 | 2825 | 484 | 1 | 1 | 0 | 16 |
| 1 | 250 | 2826 | 488 | 1 | 1 | 0 | 16 |
| 2 | 0 | 2835 | 0 | 1 | 1 | 0 | 16 |
| 2 | 30 | 2824 | 466 | 1 | 1 | 0 | 16 |
| 2 | 120 | 2826 | 478 | 1 | 1 | 0 | 16 |
| 2 | 250 | 2825 | 0 | 1 | 1 | 0 | 16 |

The first tone's data activity started later than the second's in this run. PCNT measures transitions, not decoded PCM. Register readbacks show digital configuration, not the analog output or the voltage on the amp enable pin.

## Upstream

No exact StickS3 first-playback report was found in M5Unified issues. [M5Unified PR #348](https://github.com/m5stack/M5Unified/pull/348) concerns cold-boot ES8311 microphone capture on StopWatch. [Bruce issue #2371](https://github.com/BruceDevices/firmware/issues/2371) reports StickS3 short-tone instability with a different audio path and board configuration.

## Battery cold-boot photo

The user heard only one tone on a battery cold boot. The device display showed both `tone()` calls returning true, BCLK present from the first post-call sample and DATA transitions by +120 ms for Tone 1 and +30 ms for Tone 2. The amp bit was 1 throughout. ES8311 SYS (0x0D) read 2 throughout, versus 1 on the USB-reset trace. DAC (0x12) read 0 and OUT (0x13) read 16. The SYS discrepancy warrants an isolated post-BCLK register-write test. It persists through both tones in the photo, so the readback alone does not establish causality.

## Battery cold-boot post-BCLK write control

Both runs played two audible tones. Mode C primed I2S with one second of silent PCM and left SYS at 2. Mode W used the same prime and changed SYS from 2 to 1 after BCLK was observed. Both returned true from both tone calls. Both had DATA transitions by +30 ms on the first audible tone. A SYS value of 2 is therefore compatible with successful playback. The two arms both prime the audio path and delay the first audible tone, so this test does not isolate priming from elapsed time.

## Equal-delay priming control

Both arms schedule the first tone at the same point after boot. Mode D waits without launching the speaker. Mode P queues a one-second zero-valued PCM buffer on the same channel before the first tone. On battery cold boot, the user heard one tone in Mode D and two in Mode P. This isolates prior activation of the audio path from elapsed boot time in this pair. It does not establish which analog or DMA startup effect produces the silent first tone, and the existing Hey Buddy priming workaround has previously shown inconsistent results.

## Volume-only control

Changing the isolated equal-tone sketch from volume 77/255 to 179/255 (about 70%) reproduced the same result on three battery cold boots: only Tone 2 was audible each time. Frequency, duration, channel and timing stayed the same.

## Arduino-ESP32 3.3.12 control

Rebuilt the unchanged 179/255 equal-tone sketch with PlatformIO Espressif32 8.0.0 and Arduino-ESP32 3.3.12, keeping M5Unified at 0.3.0 (`96576a1`) and the same installed M5 dependencies. The user reported the same first-tone behavior on battery cold boot.
