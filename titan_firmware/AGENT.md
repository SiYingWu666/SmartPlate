# SmartPlate Competition Agent Notes

## Main

- This project is the competition-clean smart plate firmware copy.
- Keep changes surgical: modify only the module needed for the requested feature or fix.
- Record important future changes in the closest section below. Prefer the matching section first when looking for project context.
- Do not reintroduce embedded test images, fixed demo meal data, temporary presentation curves, or always-on development MSH test commands.

## AI / YOLO

- AI recognition runs only when START opens a sampling window.
- The AI loop captures camera frames, runs the model, decodes YOLO outputs, and stores stable per-slot class results.
- A failed sampling window must not write placeholder food data. It should return to idle and surface the proper TJC warning.
- Board-side postprocess lives in `src/yolo/`; keep class IDs aligned with the trained model.

## TJC Serial Screen

- TJC screen uses UART0 at 115200 baud. Only the TJC screen thread should write TJC controls.
- TJC command receive code should parse commands and post actions; it must not block on camera, NPU, WiFi, or long UI progress.
- START triggers a non-blocking AI sampling request. SAVE uploads only when both before and after samples are valid.
- Login success enters `box_standard`; ZERO_CAL sends `$CMD,START\r\n` to RA6M5, drives `bs_bar`, then enters page0.
- Development screen commands are hidden by default behind `SMART_PLATE_DEV_TEST_ENABLE`.

## UART5 / Weight Temperature

- RA6M5 telemetry format is `$HP,seq,temp1,temp2,temp3,hx1,hx2,hx3,hx4,stable_mask,error_mask`.
- UART5 receives telemetry and updates cached sensor values. It must not write TJC controls directly.
- Current physical slot-to-HX mapping:
  - slot0 -> HX4, fixed temperature 42 C
  - slot1 -> HX3, TEMP3
  - slot2 -> HX2, TEMP1
  - slot3 -> HX1, TEMP2
- Keep the mapping centralized in `src/hal_entry.c` so TJC display, AI sample storage, calorie calculation, and upload metadata stay consistent.

## Cloud Upload

- SAVE uses real smart plate state, not fixed demo packets.
- `cloud_upload_request_state_async()` requires both before and after samples.
- Allergy check is requested only after the first valid before sample is written.

## Competition Cleanliness

- Removed from this copy: build outputs, official face-detection README content, fixed A/B meal data, embedded RGB565 test image, temporary TJC demo curves, PC raw-output tools, and FSP screenshot figures.
- Keep `README.md` and `README_zh.md` focused on the smart plate product, not the original board example.
- Keep WiFi credentials configurable through macros; avoid scattering passwords through documentation or source comments.
