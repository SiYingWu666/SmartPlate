# SmartPlate

SmartPlate is a smart meal tray prototype for food recognition, weight and
temperature acquisition, touch-screen interaction, and cloud-side meal records.

## Repository Layout

```text
titan_firmware/       Titan board firmware: AI recognition, TJC HMI, UART5 sensor link, WiFi and cloud upload
ra6m5_firmware/       RA6M5 firmware: HX711 weight, temperature acquisition, and UART protocol
cloud_open_source/    Flask data relay and React web dashboard
```

## System Flow

1. The Titan board runs the food detection model and maps recognized dishes to
   tray slots.
2. The RA6M5 board samples weight and temperature data, then sends `$HP,...`
   frames to Titan.
3. Titan merges food names, slot weights, temperatures, calories, and warning
   states, then updates the TJC serial screen.
4. Before/after meal records can be uploaded to the Flask relay and viewed from
   the React dashboard.

## Firmware Notes

- `titan_firmware/` is the cleaned competition firmware based on RT-Thread
  Studio for the Titan board.
- `ra6m5_firmware/` is the cleaned RA6M5 source tree. Build outputs such as
  `Objects/`, `Listings/`, `.hex`, `.axf`, `.map`, `.o`, and `.d` are not
  included.
- Runtime/generated outputs are intentionally ignored by the repository
  `.gitignore`.

## Cloud Dashboard

```bash
cd cloud_open_source/web
npm install
npm run build

cd ../server
pip install -r requirements.txt
python app.py
```

Open:

```text
http://127.0.0.1:5000
```

## Safety

This repository does not include `.env` files, runtime upload logs, compiled
firmware images, or local build directories. The default competition AP can be
configured in firmware source macros.
