# Ward Water Supply Measurement & Equity Dashboard

## Problem, in two lines
Water supply to wards is scheduled but never measured, so when residents complain some wards get far less
water than others, the corporation has no data to check the complaint against or to fix the schedule with.

## What this project does
A simulated sensing node measures flow at each ward's supply point and reports it in a standard format;
a web dashboard lists every reading, lets staff search/filter it, opens any single reading with a
derived total, and shows a ward-by-ward comparison so under-supplied wards are visible at a glance.

## How to run it
1. **Dashboard**: open `dashboard.html` in a browser (or serve the folder, e.g. `python3 -m http.server`,
   then visit `http://localhost:8000/dashboard.html`). It automatically loads `data/ward_readings.json`.
   Using a local server rather than double-clicking the file avoids browser fetch-security issues.
2. **Sensing node**: go to [wokwi.com](https://wokwi.com), start a new ESP32 project, paste in
   `esp32_sensing_node.ino`, wire a potentiometer to GPIO34 and a push-button to GPIO25 (see comments
   at the top of the file), and press Play. Turn the potentiometer knob to change the simulated flow;
   press the button to simulate the valve opening. Readings print to the Serial Monitor as JSON.
3. To connect the two for real, you would forward the ESP32's JSON lines into `ward_readings.json`
   (e.g. over Wi-Fi to a small server, or a serial-to-file script) so the dashboard reflects live data.
   **This bridge is not built in this version** — see "What is not finished" below.

## Field meanings (`data/ward_readings.json`)
| Field | Meaning | Values |
|---|---|---|
| `reading_id` | Unique ID for one measurement | `R001`, `R002`, ... |
| `ward` | Which ward the supply point belongs to | `Ward-1` … `Ward-6` |
| `flow_litres` | Litres delivered during that reading's interval | number, or `null` if the sensor failed to report |
| `valve_state` | Whether the supply valve was open at that time | `OPEN` / `CLOSED` |
| `recorded_at` | Timestamp of the reading | ISO 8601, e.g. `2026-07-18T06:00:00` |
| `device_id` | Which physical sensor took the reading | e.g. `ESP32-W1-01` |

### The three deliberate awkward cases (and why they're there)
- **`R013` — missing value**: `flow_litres` is `null`. Forces the dashboard to show "not recorded" rather
  than crashing on a math operation, and to exclude it from any total.
- **`R022` — outlier**: `flow_litres = 4820.0`, far beyond what this pipe can physically carry. Forces a
  plausibility check; the dashboard flags it as `OUTLIER` and excludes it from ward totals.
- **`R031`–`R033` — stuck sensor**: identical `flow_litres = 33.3` repeated across three different
  timestamps for Ward-4. A real sensor's reading always drifts slightly; three identical values in a row
  means the sensor is frozen, not that supply is perfectly constant. Flagged as `STUCK?`.

## How the derived figure is calculated
Opening any reading shows, at the top: **total litres delivered to that ward across all its valid
readings**, the number of valid readings counted, and the number of distinct days those readings span.
"Valid" excludes any reading flagged as missing, an outlier (>500 L), or stuck. This is a plain sum:

```
total = Σ (flow_litres) for all readings where ward matches AND flow_litres is a real, plausible, non-stuck value
```

The overview bar chart at the top of the dashboard applies the same rule per ward, and marks a ward as
"noticeably low" if its total is below 70% of the town average across wards — this is what makes an
under-supplied ward visible without opening every record.

## Manual check (do this yourself before you demo)
Pick one ward, e.g. Ward-1, and add up `flow_litres` for its rows in `ward_readings.json` by hand or in a
calculator. Compare it to the number shown at the top of that ward's detail view. They must match exactly.

## Test log
Record your own results here before submitting:

| Test | Steps | Expected | Actual | Pass? |
|---|---|---|---|---|
| Normal case | Open a plain reading (e.g. R001) | Shows all fields, correct ward total | | |
| Missing value | Open R013 | Shows "not recorded", excluded from total | pass| |
| Outlier | Open R022 | Flagged OUTLIER, excluded from total |pass | |
| Stuck sensor | Open R031 | Flagged STUCK?, excluded from total |pass | |
| Search | Type "Ward-4" in search | List narrows, count updates live | | |
| Filter | Select valve = CLOSED | Only CLOSED rows shown | | |
| No network | Turn off Wi-Fi, reopen dashboard.html locally | Page still loads from local JSON file | | |
| Empty data | Point the page at an empty `[]` file | "No readings found" message, not a blank screen | | |
| Bad path | Rename the JSON file temporarily | Clear error message, not a silent failure | | |
| Hand check | Sum Ward-1's flow_litres manually | Matches the dashboard's total exactly | | |

## What is not finished
- The ESP32 sketch and the dashboard are **not yet wired together live** — the sketch prints JSON to
  Serial, but nothing currently appends that into `ward_readings.json` automatically.
- No authentication/login — this is a prototype for demonstration, not a production system.
- The "noticeably low" 70%-of-average threshold is a simple starting rule, not a validated policy;
  the corporation would need to decide the real threshold for flagging inequity.
- Only simulated hardware (Wokwi) has been used, per the assessment's simulation-only requirement —
  no physical flow sensor has been tested.

## Screenshots
Add 4 screenshots here (main list, a filtered search, the detail view, the Wokwi simulation running).

### Demo Video

Project Demo Video:
[Watch the Demo Video](https://drive.google.com/file/d/19m232EhYPxJUvGbHv-PTdHsELWZbAGv5/view?usp=sharing)
