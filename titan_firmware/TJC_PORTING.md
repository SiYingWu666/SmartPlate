# TJC Serial Screen Porting Guide

This document describes the TJC/USART-HMI feature set currently used by
`SmartPlate_competition`, and what another board/project needs
to provide when porting the screen logic.

## 1. Hardware And Serial Settings

Current Titan side:

```text
TJC screen UART : uart0
Baud rate       : 115200
Format          : 8N1
Console UART    : uart8
RA6M5 sensor UART: uart5
```

Wiring:

```text
TJC TX  -> target board UART RX
TJC RX  -> target board UART TX
TJC GND -> target board GND
```

Important:

- TJC is TTL UART, not RS232.
- Keep exactly one task/thread writing TJC UART commands.
- The RX thread may parse commands, but it must not block, run AI, or update
  UI controls directly.

## 2. Source Files To Port

Minimum TJC/UI modules:

```text
src/tjc/tjc.c
src/tjc/tjc.h
src/smart_plate/smart_plate_ui.c
src/smart_plate/smart_plate_ui.h
src/smart_plate/smart_plate_state.c
src/smart_plate/smart_plate_state.h
src/smart_plate/SConscript
```

Integration points from `src/hal_entry.c`:

```text
tjc_screen_thread_entry()
tjc_start_rx_thread_entry()
tjc_command_to_action()
tjc_post_ui_action()
tjc_screen_start()
tjc_start_rx_start()
hp_uart5_start()
ai_collect_request_start()
ai_collect_add_detections()
ai_collect_finish_if_due()
smart_plate_apply_hp_sensor_sample()
```

Cloud upload integration, if the target board also keeps WiFi/cloud:

```text
applications/cloud_upload/cloud_upload.c
applications/cloud_upload/cloud_upload.h
```

## 3. TJC Transport Rules

Every command sent to TJC ends with:

```text
FF FF FF
```

Examples:

```text
page page0 FF FF FF
s0_food.txt="米饭" FF FF FF
s0_w.val=239 FF FF FF
s0_temp.val=45 FF FF FF
total_kcal.val=320 FF FF FF
```

The current TJC driver exposes:

```c
int  tjc_init(const char *uart_name, int baudrate);
int  tjc_read_byte(uint8_t *byte);
void tjc_send_page(const char *page_name);
void tjc_set_text(const char *obj, const char *text);
void tjc_set_num(const char *obj, int value);
void tjc_clear_screen(void);
void tjc_show_food_list(const tjc_food_info_t *foods, int count);
void tjc_show_food_name(int index, const char *name);
void tjc_show_food_weight(int index, int weight_g);
void tjc_show_food_temp(int index, int temp_c);
void tjc_show_food_kcal_total(int kcal);
void tjc_set_temp_alarm(int index, int alarm);
```

Text encoding:

- The HMI project currently uses GB2312/GBK-style Chinese text.
- Chinese strings in firmware are stored as escaped GBK bytes where needed.
- Do not blindly send UTF-8 Chinese unless the HMI project is changed to match.

## 4. HMI Commands Sent By Buttons

In TJC, configure button release events with `printh ... ff ff ff`.

Common commands:

```text
START        : printh 53 54 41 52 54 ff ff ff
SAVE         : printh 53 41 56 45 ff ff ff
HIST         : printh 48 49 53 54 ff ff ff
STAT         : printh 53 54 41 54 ff ff ff
SHOW_HOME    : printh 53 48 4F 57 5F 48 4F 4D 45 ff ff ff
HOME         : printh 48 4F 4D 45 ff ff ff
WIFI_CONNECT : printh 57 49 46 49 5F 43 4F 4E 4E 45 43 54 ff ff ff
WIFI_STATUS  : printh 57 49 46 49 5F 53 54 41 54 55 53 ff ff ff
```

Login commands:

```text
GUEST        : printh 47 55 45 53 54 ff ff ff
ACCOUNT      : printh 41 43 43 4F 55 4E 54 ff ff ff
L1_REQ       : printh 4C 31 5F 52 45 51 ff ff ff
L2_REQ       : printh 4C 32 5F 52 45 51 ff ff ff
LCANCEL      : printh 4C 43 41 4E 43 45 4C ff ff ff
LOGIN_1      : compatibility alias for L1_REQ
LOGIN_2      : compatibility alias for L2_REQ
LOG_BACK     : compatibility command, logs only in current code
```

Tare / standardization command:

```text
ZERO_CAL     : printh 5A 45 52 4F 5F 43 41 4C ff ff ff
```

## 5. Thread And Data Flow

Current rule:

```text
TJC RX thread
    -> read uart0 bytes
    -> parse command ending FF FF FF
    -> post smart_plate_action_t
    -> no blocking, no screen writes

TJC screen/action thread
    -> waits for action semaphore
    -> calls smart_plate_handle_action()
    -> only thread that writes TJC controls

AI main loop
    -> idle until START requests a 5 second sample window
    -> sensor_snapshot / RunModel / YOLO decode run here
    -> window end writes before/after sample
    -> posts AI_SAMPLE_DONE

UART5 HP thread
    -> parses RA6M5 $HP frames continuously
    -> updates latest cached temp/weight
    -> does not write TJC directly
```

The port must preserve this separation. The most common bug is writing TJC from
more than one thread.

## 6. Main Pages And Controls

### page0: home / meal result

Food rows:

```text
slot0: s0_food, s0_w, s0_temp
slot1: s1_food, s1_w, s1_temp
slot2: s2_food, s2_w, s2_temp
slot3: s3_food, s3_w, s3_temp
```

Other page0 controls:

```text
total_kcal
wifi_status
```

Temperature alarm variables:

```text
va0, va1, va2, va3
0 = normal
1 = too hot, temp >= 60 C
2 = too cold, temp < 35 C
```

### box_standard: tare / standardization

Controls:

```text
bs_bar
```

Flow:

```text
login success -> page box_standard
ZERO_CAL received
    -> Titan sends "$CMD,START\r\n" to RA6M5 over uart5
    -> bs_bar runs 0..100 over about 3 seconds
    -> auto page0 refresh
```

The current code does not wait for RA6M5 ACK; uart5 write success is treated as
enough for v1.

### page1: START progress

Controls:

```text
p1_bar
p1_step
```

Current display-only stages:

```text
capture: 0 -> 25
AI inference: 25 -> 55
weight/temp fusion: 55 -> 80
done: 80 -> 100
```

### page2: SAVE progress

Controls:

```text
p2_title
p2_step
p2_msg
p2_bar
```

SAVE only uploads when both before and after samples are valid. SAVE does not
start AI and does not recapture sensor data.

### page4: normal WiFi page

Controls:

```text
wifi_name
wifi_msg
ip_txt
wifi_status
p4_connect
```

Used when no account-login pending state exists.

### page7: login WiFi page

Controls:

```text
p7_name
p7_msg
p7_ip
```

Used only when account login is pending.

### page5: temperature warning page

Controls:

```text
warn_title
warn_msg
warn_temp
warn_tip
```

Used by high/low temperature checks.

## 7. Popup Pages

### box_after

Used when SAVE is pressed before valid before/after data exists.

Controls:

```text
baf_title
baf_msg
baf_again
baf_later
```

### box_towifi

Used by normal SAVE flow when WiFi is disconnected.

Controls:

```text
btw_title
btw_msg
btw_conn
btw_later
```

### box_towifi_2

Used by account-login flow when WiFi is disconnected.

Controls:

```text
btw2_title
btw2_msg
btw2_conn
btw2_cancel
```

### box_account

Account selection / account entry prompt.

Controls:

```text
bac_title
bac_tip
bac_acc1
bac_acc2
bac_guest
bac_back
```

### box_weight

Weight or temperature data problem.

Controls:

```text
bw_title
bw_msg
bw_tip
bw_zero
bw_retry
bw_back
```

Current real trigger:

- START window finds food, but latest UART5 temp/weight sample is not valid.

Manual test variants:

```text
smart_box_test weight
smart_box_test weight_neg
smart_box_test weight_over
smart_box_test weight_unstable
smart_box_test moved
```

### box_vision

Vision / AI recognition problem.

Controls:

```text
bv_title
bv_msg
bv_tip
bv_retry
bv_back
```

Current real trigger:

- START 5-second AI window ends with no valid dish result.

### box_hardware

Hardware/communication problem.

Controls:

```text
bhw_title
bhw_msg
bhw_tip
bhw_retry
bhw_back
```

Current real trigger:

- ZERO_CAL tries to send `$CMD,START\r\n` to RA6M5 and uart5 write fails.

### box_health

Health/allergy/diet reminder.

Controls:

```text
bh_title
bh_msg
bh_tip
bh_ok
bh_back
```

Current real trigger:

- Cloud response contains a food warning code.
- Manual `smart_box_test health`.

## 8. START / SAVE Logic

### START

START is non-blocking at the UART RX layer.

Behavior:

```text
1st START -> bind before/sample[0]
2nd START -> bind after/sample[1]
3rd START -> new meal, bind before/sample[0]
```

Rules:

- If AI is already collecting, repeated START is ignored/logged and does not
  reset the current window.
- AI window length is about 5 seconds.
- Window result chooses stable dishes by ROI slot.
- If no valid dish: show `box_vision`, do not write sample.
- If food exists but UART5 temp/weight is invalid: show `box_weight`, do not
  write sample.
- If both AI and sensor data are valid: write before/after sample, refresh
  page0 once.
- First valid before sample triggers async allergy check after the sample is
  written, not when START is pressed.

### SAVE

SAVE rules:

- SAVE does not start AI.
- SAVE does not collect new UART5 data.
- SAVE only uploads when `before_valid && after_valid`.
- If before/after missing: show `box_after`.
- If WiFi missing during Save: show `box_towifi`.
- If valid and WiFi connected: page2 progress and async before-after upload.

## 9. Login And WiFi Flow

User types:

```text
GUEST -> guest
L1_REQ / LOGIN_1 -> elder
L2_REQ / LOGIN_2 -> worker
```

Flow:

```text
GUEST
    -> clear pending login
    -> set guest
    -> box_standard

L1_REQ / L2_REQ
    -> if WiFi connected: set user -> box_standard
    -> if WiFi disconnected: set pending login -> box_towifi_2

WIFI_CONNECT while pending login
    -> enter page7
    -> mark login_wifi_connecting=1
    -> start/advance WiFi connection
    -> do not assume success immediately

WIFI_STATUS while pending login
    -> refresh page7 p7_name/p7_msg/p7_ip
    -> if connected: set pending user -> box_standard
    -> if failed: stay page7 and show connection failure

LCANCEL
    -> clear pending login and login_wifi_connecting only
    -> HMI page instruction decides where to go
```

Without pending login, `WIFI_CONNECT/WIFI_STATUS` control normal page4 WiFi.

Default WiFi in current project. These values are centralized as macros and can
be overridden at build time for a different competition AP:

```text
SSID     : SmartPlate_AP
Password : configured by SMART_PLATE_WIFI_PASS
```

## 10. UART5 RA6M5 Protocol

RA6M5 sends temp/weight frames:

```text
$HP,seq,temp1,temp2,temp3,hx1,hx2,hx3,hx4,stable_mask,error_mask
```

Example:

```text
$HP,12,31,30,31,0,102,0,0,7F,00
```

Stable mask:

```text
bit0 = HX1 stable
bit1 = HX2 stable
bit2 = HX3 stable
bit3 = HX4 stable
bit4 = TEMP1 valid
bit5 = TEMP2 valid
bit6 = TEMP3 valid
```

Error mask:

```text
bit0 = HX1 error
bit1 = HX2 error
bit2 = HX3 error
bit3 = HX4 error
bit4 = ADC error
bit5 = UART error
```

Titan sends command to RA6M5 during ZERO_CAL:

```text
$CMD,START\r\n
```

Current physical slot-to-HX mapping:

```text
slot0 -> HX4, fixed 42 C
slot1 -> HX3, TEMP3
slot2 -> HX2, TEMP1
slot3 -> HX1, TEMP2
```

## 11. AI / ROI / Food Display Mapping

Current physical slot order:

```text
slot0 = top-left long
slot1 = top-right
slot2 = bottom-left
slot3 = bottom-middle
bottom-right = tray display area, no ROI
```

Runtime uses ROI assignment in `g_tray_slot_rois`. Detected dishes are assigned
to physical slots by the detection center point. Same dish class is not intended
to fill multiple slots.

Page0 displays physical slot order, not AI detection order.

## 12. Temperature Alarm Rules

Each food row has an alarm variable:

```text
va0, va1, va2, va3
```

Values:

```text
0 = normal
1 = too hot, temp >= 60 C
2 = too cold, temp < 35 C
```

These are separate from page5 high/low temperature warning pages. The alarm
variables are row-level indicators; page5 is a full-page warning.

## 13. History And Status Pages

History page uses recent saved meal records.

Controls:

```text
h0_time, h0_kcal, h0_sync
h1_time, h1_kcal, h1_sync
h2_time, h2_kcal, h2_sync
```

Status page uses:

```text
stat_wifi
stat_cloud
stat_pending
stat_user
```

The exact page numbers depend on the HMI project, but the current firmware sends
history/status actions through `HIST` and `STAT`.

## 14. MSH Test Commands

Development test commands are available only when `SMART_PLATE_DEV_TEST_ENABLE`
is set to `1`:

```text
smart_box_test after
smart_box_test towifi
smart_box_test towifi2
smart_box_test weight
smart_box_test weight_neg
smart_box_test weight_over
smart_box_test weight_unstable
smart_box_test moved
smart_box_test vision
smart_box_test hardware
smart_box_test health
smart_box_test account
smart_box_test page7

smart_login_test acc1_wifi_off
smart_login_test acc2_wifi_off
smart_login_test acc1_wifi_on
smart_login_test acc2_wifi_on

smart_vision_fail_test fail
smart_vision_fail_test success
smart_vision_fail_test reset
```

These are for UI branch testing. `smart_login_test` does not change the real
WiFi driver state; it only simulates login branches.

## 15. Minimal Porting Checklist

1. Bring up target UART and confirm TJC receives:

```text
page page0 FF FF FF
s0_food.txt="---" FF FF FF
s0_w.val=0 FF FF FF
```

2. Port `src/tjc` and confirm only one writer thread calls `tjc_set_*()`.
3. Port `smart_plate_state` and `smart_plate_ui`.
4. Add RX command parser for `START/SAVE/ZERO_CAL/WIFI_* /login` commands.
5. Wire target board's AI result into `ai_collect_add_detections()` equivalent.
6. Wire target board's sensor frame into the latest HP cache equivalent.
7. Test popup pages with `smart_box_test`.
8. Test login:

```text
GUEST -> box_standard -> ZERO_CAL -> page0
L1_REQ disconnected -> box_towifi_2 -> page7 -> box_standard
```

9. Test START:

```text
valid AI + valid HP -> page0 refresh
no AI -> box_vision
AI but no HP -> box_weight
```

10. Test SAVE:

```text
missing before/after -> box_after
before+after valid and WiFi connected -> page2 upload
```

## 16. Things The Other Board Must Decide

- Which UART replaces Titan `uart0` for TJC.
- Which UART replaces Titan `uart5` for RA6M5, or whether RA6M5 is absent.
- Whether the target uses RT-Thread device APIs compatible with
  `rt_device_find/open/read/write`.
- Whether the HMI project keeps the same page/control names.
- Whether Chinese text remains GB2312/GBK or changes to another encoding.
- Whether WiFi/cloud features are kept, stubbed, or removed.

Keep the first port small: get page switching and four page0 rows working first,
then add START/SAVE, then add login/WiFi, then add AI and RA6M5 data.
