# Light Sleep Monitor Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Log actual Light Sleep activity every 10 seconds on the Smart Light serial monitor.

**Architecture:** A small PM module configures the existing 40--160 MHz automatic Light Sleep policy, registers ESP-IDF enter/exit callbacks, and owns a monitor task that prints interval statistics. Application startup delegates PM setup to the module.

**Tech Stack:** ESP-IDF 5.4.4, `esp_pm`, FreeRTOS, ESP32-C3.

**Spec:** `smart_light_project/docs/superpowers/specs/2026-12-05-light-sleep-monitor-design.md`

## Global Constraints

- Modify only `smart_light_project`.
- Preserve automatic Light Sleep, not Deep Sleep.
- Log aggregated statistics every 10 seconds; never log every sleep entry.
- Preserve existing 40--160 MHz CPU limits.

## Review Focus

- Callback configuration disabled: build configuration must enable it.
- No actual sleep during a 10-second interval: log must remain safe and show zero statistics.
- Callbacks run in timing-sensitive PM context: they must only update `volatile` counters.
- Counter overflow: use deltas, which remain correct across unsigned wraparound for normal intervals.
- Existing app startup: PM initialization failure must stop startup as the prior `ESP_ERROR_CHECK(esp_pm_configure())` did.

---

### Task 1: Define and test the monitor integration

**Files:**
- Modify: `smart_light_project/tests/test_build_config.ps1`
- Modify: `smart_light_project/sdkconfig.defaults`
- Modify: `smart_light_project/sdkconfig`
- Modify: `smart_light_project/main/CMakeLists.txt`
- Modify: `smart_light_project/main/include/app.h`

**Interfaces:**
- Produces: `esp_err_t app_pm_init(void)` declared in `app.h` and `app_pm.c` registered in the component build.

- [ ] **Step 1: Write the failing configuration test**

Extend `test_build_config.ps1` to require `CONFIG_PM_LIGHT_SLEEP_CALLBACKS=y`, `app_pm.c` in the component sources, and the `app_pm_init` declaration.

- [ ] **Step 2: Run the test to verify it fails**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\test_build_config.ps1`

Expected: FAIL because the Light Sleep callback monitor is not yet configured.

- [ ] **Step 3: Add only the configuration and public interface**

Set `CONFIG_PM_LIGHT_SLEEP_CALLBACKS=y`; declare `esp_err_t app_pm_init(void)`; list `app_pm.c` in the component source list.

- [ ] **Step 4: Run the configuration test to verify it passes**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\test_build_config.ps1`

Expected: PASS.

### Task 2: Implement and connect interval logging

**Files:**
- Create: `smart_light_project/main/app_pm.c`
- Modify: `smart_light_project/main/app_main.c`

**Interfaces:**
- Consumes: `app_pm_init(void)` from Task 1.
- Produces: 10-second `app-pm` log containing `enter`, `slept`, percentage and average duration.

- [ ] **Step 1: Implement `esp_err_t app_pm_init(void)`**

Configure PM at 40--160 MHz with automatic Light Sleep, register enter/exit callbacks, and create a low-priority monitor task. Callbacks only update volatile counters. The task emits one aggregated `ESP_LOGI` line each 10 seconds.

- [ ] **Step 2: Replace the inline PM configuration in `app_main.c`**

Call `ESP_ERROR_CHECK(app_pm_init())` at the previous PM configuration location.

- [ ] **Step 3: Run the configuration regression test**

Run: `powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\test_build_config.ps1`

Expected: PASS.

- [ ] **Step 4: Build the firmware when ESP-IDF tools are available**

Run: `idf.py build`

Expected: successful ESP32-C3 firmware build. If the local ESP-IDF virtual environment is still missing, record that environment blocker rather than claiming a build result.
