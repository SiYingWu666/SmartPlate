# SmartPlate Competition Firmware

This project is the competition firmware for an AI-assisted smart meal tray built on the Renesas Titan board and RT-Thread.

## Main Features

- Camera-driven food recognition with an Ethos-U55 accelerated YOLO model.
- UART5 protocol integration with the RA6M5 weight/temperature board.
- TJC USART HMI display workflow, including login, WiFi handoff, tare progress, meal sampling, warning boxes, and save status.
- START-triggered AI sampling window for before/after meal records.
- Cloud upload of real before-after intake data and allergy-check requests.

## Runtime Flow

1. User logs in through the TJC screen.
2. Firmware enters the tare page and sends `$CMD,START\r\n` to RA6M5 when the screen requests calibration.
3. TJC START opens a 5 second AI sampling window.
4. AI recognition results are fused with the latest valid UART5 weight/temperature data.
5. Valid before/after samples are stored in `smart_plate_state_t`.
6. SAVE uploads the before-after intake JSON only when both samples are valid.

## Key Modules

- `src/hal_entry.c`: board startup, AI loop, UART5 parser, TJC action dispatch, slot/weight mapping.
- `src/yolo/`: board-side YOLO decode, filtering, and NMS.
- `src/tjc/`: TJC serial write helpers.
- `src/smart_plate/`: smart plate state and TJC UI workflow.
- `applications/cloud_upload/`: cloud JSON build and upload.
- `src/models/`: compiled model source generated from the RUHMI conversion flow.

## Hardware Interfaces

- TJC screen: UART0, 115200 baud.
- RA6M5 weight/temperature board: UART5, `$HP,...` telemetry and `$CMD,START\r\n` tare command.
- Camera: CEU RGB565 input.
- Display: LCD framebuffer in HyperRAM.

## Notes

- This competition copy removes embedded test images, fixed demo food data, temporary presentation curves, and development-only PC tooling.
- Development MSH test commands are hidden by default behind `SMART_PLATE_DEV_TEST_ENABLE`.
- Slot-to-HX mapping is defined in `src/hal_entry.c` and must stay aligned with the physical tray wiring.
