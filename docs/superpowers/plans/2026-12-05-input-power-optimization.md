# Input Power Optimisation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Permit automatic Light Sleep by replacing 20 ms input polling with GPIO interrupts and slower mode-specific ADC samples.

**Architecture:** `app_input.c` owns a GPIO ISR event queue and debounce deadlines. The same input task blocks on that queue until either a button event or its next ADC deadline; it samples only the active mode's sensor.

**Tech Stack:** ESP-IDF 5.4.4 GPIO ISR service, FreeRTOS queue, ADC oneshot.

**Spec:** `smart_light_project/docs/superpowers/specs/2026-12-05-input-power-optimization-design.md`

## Global Constraints

- Modify only `smart_light_project`.
- Preserve GPIO10 Power, GPIO9 Mode, GPIO1 potentiometer and GPIO0 LDR assignments.
- Preserve short/5-second/10-second Mode-button behavior.
- Do not read LDR in Manual or potentiometer in Auto.

## Review Focus

- Button bounce must not cause repeated toggle actions.
- A held Mode button must retain its 5-second and 10-second reset actions.
- A GPIO event must wake the task immediately, rather than wait for an ADC deadline.
- No LDR sample may be posted while the device remains in Manual.
- No busy loop may occur when an ADC/button deadline is due.

---

### Task 1: Test the optimized input contract

**Files:**
- Modify: `smart_light_project/tests/test_build_config.ps1`

**Interfaces:**
- Produces: a static regression check that the input module uses GPIO interrupts and defines the 250 ms/500 ms intervals.

- [ ] **Step 1: Write a failing static integration check**

Require `GPIO_INTR_ANYEDGE`, `xQueueSendFromISR`, `POT_SAMPLE_PERIOD_MS 250`, `LDR_SAMPLE_PERIOD_MS 500`, and mode-specific sampling symbols in `app_input.c`.

- [ ] **Step 2: Run the check to verify it fails**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\test_build_config.ps1`

Expected: FAIL because the existing input implementation polls every 20 ms.

### Task 2: Replace input polling

**Files:**
- Modify: `smart_light_project/main/app_input.c`

**Interfaces:**
- Consumes: `app_post`, `app_snapshot`, `app_cloud_reset`, GPIO10/GPIO9 and the configured ADC channels.
- Produces: event-driven power/mode buttons and 250/500-ms mode-specific ADC reporting.

- [ ] **Step 1: Add ISR queue and debounced button handling**

Use an any-edge GPIO ISR to enqueue the changed pin. In task context, defer each button state evaluation by 30 ms after its last edge and preserve existing press/release semantics.

- [ ] **Step 2: Add mode-specific ADC deadlines**

Use a blocking queue wait until the next debounce or ADC deadline. In Manual post only `SL_POT` from an 8-sample average every 250 ms. In Auto post only `SL_SENSOR` from an 8-sample average every 500 ms.

- [ ] **Step 3: Run static regression test**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\test_build_config.ps1`

Expected: PASS.

- [ ] **Step 4: Build firmware when ESP-IDF tools are available**

Run: `idf.py build`

Expected: successful build. If the ESP-IDF Python environment is still missing, report that blocker and do not claim build success.
