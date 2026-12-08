# Live demonstration — board + local dashboard

**Product:** ParcelSense AI, offline on-device package-handling monitor  
**Hardware:** RT-Thread RT-Spark (STM32F407ZGT6), ST-Link VCP on `COM7`  
**Dashboard:** local Field Desk at `http://127.0.0.1:5173` (or the port printed by Vite)  
**Length:** about 4 minutes  
**Recorded evidence:** validation **58/60 (96.7%)**, macro-F1 **0.967**; held-out macro-F1 0.933; 50 timing samples; 15-minute offline soak; restart/recovery.

The dashboard is a **review companion**. It imports a board CSV and shows traces, labels, and the held-out model report. It does **not** connect live to the board or run the classifier; the LCD and on-device model are the product.

> **Recorded instead (2026-12-09).** The submitted video is board-only and the dashboard segment was dropped. Artifacts: `evidence/hardware/ParcelSense_Lab4_Final.mp4` (1:33, closing on a 16 s network-disabled beat), the 6:05 evidence reel `ParcelSense_Offline_Demo_2026-12-09.mp4` (single unbroken 5:05 power-bank take, then two clips labelled supplementary), the 5:05 take itself `ParcelSense_Offline_PowerBank5min_2026-12-09.mp4`, and the 3:03 legible take embedded in the film. Audio is gated to device sounds; room tone is muted. The rest of this file is the re-shoot plan, and its shot list matches what was recorded apart from the dashboard segment.

## Before recording

1. **Board.** Connect the RT-Spark over ST-Link. At rest, confirm the LCD shows `STABLE`. The `PKG` row is advisory context and may read `NEAR` or `NONE`; it does not gate the classifier. If the state is `UNAVAILABLE`, wait one 2-second window.
2. **Buzzer.** If the footer says `K1 UNMUTE`, press **KEY1**. Press **WKUP** once to confirm the beep.
3. **Dashboard.** Start the local app:

   ```sh
   cd frontend
   npm run dev:local
   ```

   Open the loopback URL it prints (normally `http://127.0.0.1:5173`). Keep the terminal running. If Python or the local API is unavailable, run `npm run dev` from `frontend/` instead; CSV/report review still works, but **Send reviewed copy** is disabled.
4. **Real CSV.** Have a board-generated capture available, normally:

   ```text
   ml/data/raw/all.csv
   ```

   `S01.csv` or `S02.csv` also work. These are raw, Git-ignored captures from the verified board. Do not use the synthetic fixture for this segment.
5. **Model report.** Have `ml/models/real/model.json` ready for the dashboard’s evaluation review.
6. **Camera.** Record landscape. Use an external microphone near the buzzer if possible. Avoid faces, personal files, and unrelated notifications.
7. **Safety.** No drops, throws, or strikes. Use the same intensities as the validation sessions.

## Shot list

| Time | Segment | Action | Expected |
|---|---|---|---|
| 0:00–0:20 | Intro | Show the board, package fixture, and LCD. Say: “The prediction path is local; no network is used.” | Running board |
| 0:20–0:45 | Status | Show the status page. Point out `PKG` context (`NEAR` or `NONE`), temperature/humidity/light, and the `STABLE` state. | Green LEDs; `STABLE` |
| 0:45–1:10 | Diagnostics/controls/service | Press **KEY2** to `DIAGNOSTICS`, again to `CONTROLS`, again to `SERVICE`. Press **WKUP** for the beep; press **KEY1** to mute/unmute. Press **KEY2** back to status. | Product modules `READY`; controls page says `LOCAL INFERENCE - NO NETWORK`; service inventory shows ES8388/RTC/flash `READY`, SD `NO CARD`, RW007 `PRIOR` |
| 1:10–1:30 | Stable | Leave the fixture completely still for one 2-second window. | `STABLE`, green matrix |
| 1:30–1:55 | Normal | Slow, small lift/tilt for about 2 seconds. No shake. | `NORMAL`, yellow matrix |
| 1:55–2:20 | Rough | Firm safe shake/tilt for about 2 seconds. No drops. | `ROUGH`, red matrix, buzzer; press **KEY1** to mute afterward |
| 2:20–3:20 | Local dashboard | Open `Data sessions` → **STM32 capture** → import `ml/data/raw/all.csv`; confirm the board-capture declaration; save; open the session. Then load `ml/models/real/model.json` in **Evaluation review**. | Trace, label counts, validation notes, held-out metrics |
| 3:20–3:40 | Evidence/close | Show the validation result: **58/60**, Stable 19/20, Normal 19/20, Rough 20/20. State the two Rough over-calls were retained and no retuning was done. | Numbers match the report/CSV |

## Dashboard steps

1. Open the local URL.
2. Go to **Data sessions**.
3. Select **STM32 capture**.
4. Import or drop `ml/data/raw/all.csv` (or `S01.csv` / `S02.csv`).
5. Read the review summary. Confirm the declaration that the file was recorded on the STM32; the app will mark it **STM32 declared · unverified**.
6. Select **Save reviewed import**, then open the saved session.
7. Show the acceleration trace, label counts, validation notes, and row preview. Say explicitly: **the labels come from the CSV; the dashboard does not make the predictions.**
8. Open **Evaluation review**, load `ml/models/real/model.json`, and show the held-out confusion/macro-F1 and real-board provenance.
9. Optional: if the local API is running, select **Send reviewed copy** and show the local SQLite copy under **Settings & privacy**. This is a local copy, not a live board feed.
10. Do not claim the dashboard is connected to the board. Its **Device status** intentionally says the live link is unverified.

## If `all.csv` is unavailable

Capture three short demo trials first, then import the resulting file:

```sh
python tools/capture_serial.py --protocol single --session DEMO --trial DEMO_STABLE_01 --label Stable --windows 1 --output ml/data/raw/DEMO.csv --no-prompt
python tools/capture_serial.py --protocol single --session DEMO --trial DEMO_NORMAL_01 --label Normal\ Handling --windows 1 --output ml/data/raw/DEMO.csv --no-prompt
python tools/capture_serial.py --protocol single --session DEMO --trial DEMO_ROUGH_01 --label Rough\ Handling --windows 1 --output ml/data/raw/DEMO.csv --no-prompt
```

Follow the LCD for each action. Import `DEMO.csv` into the dashboard. This is a demo capture, not new training or validation evidence.

## If a class misses

- **Stable reads Normal/Rough:** wait one more window; confirm the fixture and cable are still.
- **Normal reads Stable:** use a slightly larger, slower lift/tilt.
- **Normal reads Rough:** reduce the intensity; no shake.
- **Rough reads Normal:** use the firm practice intensity.
- **No package:** reposition the fixture; the AP3216C gate is provisional.
- **Unavailable:** reset and confirm boot/self-test; do not present a stale label.

Repeat honestly; the recorded validation already includes two errors.

## Close

State the limitations: one board/operator, advisory package proximity, two validation errors, and service-mode results for ES8388/RTC/flash `READY`, microSD `NO CARD`, and RW007 `PRIOR`. The product is an educational prototype, not a damage or safety guarantee.

## After recording

1. Save the video outside the repository unless a committed copy is explicitly required.
2. Take final photos: board revision, LCD in each state, diagnostics page, and the full setup.
3. Fill the student/section/date fields in the report and regenerate the PDF.
4. Stop both local services with **Ctrl+C**; leave the firmware and raw captures intact.
