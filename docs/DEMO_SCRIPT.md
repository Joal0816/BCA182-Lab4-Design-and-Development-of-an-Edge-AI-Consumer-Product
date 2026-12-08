# Live product demonstration script

**Product:** ParcelSense AI — offline, on-device package-handling monitor  
**Hardware:** RT-Thread RT-Spark (Spark-1), STM32F407ZGT6, ST-Link VCP on `COM7`  
**Firmware:** current working tree with the installed real tree; see `firmware/src/parcel_model.c`  
**Demo length:** about 3 minutes (4 minutes maximum)  
**Evidence already recorded:** 150-window real dataset; held-out macro-F1 0.933; independent 20-per-state validation **58/60 (96.7%)**, macro-F1 **0.967**; 50 timing samples; 15-minute offline soak; restart/recovery. See the [report](BCA182_Lab4_Report.pdf) and [validation rows](../evidence/tests/validation-trials.csv).

## Before recording

1. **Power and link.** Connect the RT-Spark over ST-Link. Open a serial monitor at 115200 baud on `COM7`:

   ```sh
   pio device monitor --port COM7 -b 115200
   ```

   Reflash only if the installed firmware is not current:

   ```sh
   pio run -t upload
   ```

2. **Confirm live inference.** At rest, the serial log should contain `infer: ... status=0 class=1` and `ui: state=STABLE pkg=1`. If it says `NO PACKAGE`, move the package fixture closer to the AP3216C; the package gate is provisional.
3. **Unmute.** If the status footer says `K1 UNMUTE`, press **KEY1** once. Press **WKUP** to confirm the test beep.
4. **Set the fixture.** Place the package or parcel-like fixture where it triggers `PKG NEAR` but remains stable on the desk. Keep the USB cable slack.
5. **Camera.** Record landscape with the LCD readable. Use an external microphone near the buzzer if possible. Do not show faces, personal messages, or unrelated files.
6. **Safety.** Use only instructor-approved handling intensity. Never drop, throw, or strike the board.

## Shot list

| Time | Shot | Action | Expected |
|---|---|---|---|
| 0:00–0:20 | Wide | Show the board, package fixture, and USB link. Say: “ParcelSense AI classifies package handling locally; no network is used by the prediction path.” | Board running; LCD readable |
| 0:20–0:45 | Boot/status | Reset the board (or show the running splash/status). Switch to the status page with **KEY2** if needed. | `PARCELSENSE` splash; `STABLE` or `NO PACKAGE`; `PKG NEAR`; temperature/humidity/light |
| 0:45–1:10 | Diagnostics/controls | Press **KEY2** to open **DIAGNOSTICS**, then again for **CONTROLS**. Press **WKUP** for the test beep; press **KEY1** to mute and again to unmute. | ICM20608, AP3216C, AHT21, DISPLAY, LEDS, BUZZER, BUTTONS all `READY`; controls page says `LOCAL INFERENCE - NO NETWORK` |
| 1:10–1:30 | Stable | Return to the status page. Leave the fixture completely still for at least one 2-second window. | LCD `STABLE`; green LED matrix; serial `class=1`; no rough alert |
| 1:30–1:55 | Normal | Perform a **slow, small lift/tilt** for about 2 seconds. Keep the cable slack. | LCD `NORMAL`; yellow matrix; serial `class=2`; no rough alert |
| 1:55–2:20 | Rough | Perform a **firm, safe shake/tilt** for about 2 seconds. Do not drop the board. | LCD `ROUGH`; red matrix; serial `class=3`; rough-alert beep; press **KEY1** to mute afterward if desired |
| 2:20–2:40 | Evidence | Show the validation CSV or report page. State: “Independent validation: 58/60, macro-F1 0.967 — Stable 19/20, Normal 19/20, Rough 20/20. Both errors were over-called Rough; nothing was retuned.” | Numbers visible and matching the committed evidence |
| 2:40–3:00 | Close | State the limitations: one board/operator, provisional package gate, two validation errors, and fitted service modules still pending. The product is an educational prototype, not a damage or safety guarantee. | Honest close; no unsupported claims |

## Exact class actions

### Stable

- Do not touch the board or fixture during the window.
- Wait for a full 2-second window; the LCD updates about every 500 ms.
- If the LCD briefly shows `NORMAL` while the fixture settles, wait for the next window rather than tapping the board.

### Normal Handling

- Use the same intensity as the successful practice: a slow, small lift and tilt, no shaking.
- Hold the motion for the full 2-second recording window.
- The LCD should show `NORMAL` with the yellow matrix. It may fall back to `STABLE` after the next still window; capture the transition while it is visible.

### Rough Handling

- Use the firm safe motion that produced `ROUGH` in practice; no drops, throws, or strikes.
- The LCD should show `ROUGH` with the red matrix, and the buzzer should alert.
- Press **KEY1** to mute the alert if needed. **KEY0** acknowledges on the serial console; it does not change the model output.

## Serial cues

The model class values are:

| Value | Class |
|---:|---|
| 1 | Stable |
| 2 | Normal Handling |
| 3 | Rough Handling |
| 0 | Unavailable / invalid window |

Useful lines:

```text
infer: seq=... us=... status=0 class=1 ...
ui: state=STABLE pkg=1 ...
```

`status=0` means a valid model result. `pkg=1` means the package gate is active. If `status` is non-zero or the class is `0`, wait for the next window or reset the board; do not present the result as a class.

## If a class misses

- **Stable reads Normal/Rough:** wait one more window; confirm the fixture and cable are not moving. Do not tap the board.
- **Normal reads Stable:** increase the lift/tilt slightly and slow it down; the motion must be visible for the full window.
- **Normal reads Rough:** reduce the intensity; use a smaller, slower tilt without shaking.
- **Rough reads Normal:** increase to the firm practice intensity; keep the motion safe.
- **No package:** reposition the fixture; the AP3216C gate is provisional.
- **Unavailable:** reset and confirm boot/self-test; do not continue with a stale label.

Repeat a missed trial honestly. The recorded validation already includes two Rough over-calls; the demo does not need to hide them.

## Optional desktop review (not the embedded demo)

The Field Desk PWA is optional and is not part of the hardware demonstration. If it is shown, use the bundled synthetic sample or an approved capture file, identify its provenance, and do not present synthetic data as board evidence. The embedded prediction path is independent of the PWA.

## After recording

1. Save the video with a date and the firmware commit. Keep it outside the repository unless the submission explicitly requires a committed copy.
2. Take final photos: board revision/silkscreen, LCD in each state, diagnostics page, and the complete setup.
3. Fill the student/section/date fields in the report and regenerate the PDF.
4. Add the video/photo locations to the submission notes; do not commit personal data or raw captures.
5. Commit and push only after the final evidence is reviewed.

## Stop

Stop the serial monitor with **Ctrl+C**. Leave the board powered only as needed. Do not erase the firmware or delete the captured evidence after the demo.
