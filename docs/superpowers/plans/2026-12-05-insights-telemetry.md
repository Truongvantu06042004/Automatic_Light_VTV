# ESP Insights Telemetry Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver readable ESP Insights diagnostics plus complete Smart Light variables and graphable metrics.

**Architecture:** Keep Espressif's built-in heap/Wi-Fi/network telemetry. Add an application diagnostics registry that describes and samples Smart Light state, and export the existing PM monitor's latest sleep percentage. Bump the application version so the generated package identifies the exact image.

**Tech Stack:** ESP-IDF 5.4.4, ESP RainMaker v1.17, ESP Insights/Diagnostics, FreeRTOS, C.

**Spec:** `docs/superpowers/specs/2026-12-05-insights-telemetry-design.md`

## Global Constraints

- Preserve all existing RainMaker commands and local control behavior.
- Use real state only; do not fabricate telemetry.
- Firmware package version must be `1.1.1`.
- Build for ESP32-C3 4 MB flash and retain both OTA app slots.

## Review Focus

- Metadata capacity must accommodate built-in plus custom Variables and Metrics.
- A disconnected Wi-Fi interface must not prevent sampling other telemetry.
- Manual mode with no LDR must report the real unavailable sensor value.
- Metric reporting must use the active Insights metadata-v1.0 API.
- PM stats reads must be safe while sleep callbacks update counters.

---

### Task 1: Provision Insights metadata capacity and release identity

**Files:**
- Modify: `sdkconfig.defaults`, `sdkconfig`, `CMakeLists.txt`
- Test: `tests/test_build_config.ps1`

- [ ] Add failing static checks for the required Insights capacities, advanced network variables and version.
- [ ] Run the check and verify it fails before the configuration changes.
- [ ] Set Variables to 48, Metrics to 32, advanced network variables on, and app version to `1.1.1`.
- [ ] Run the static check again and verify it passes.

### Task 2: Export complete Smart Light Insights telemetry

**Files:**
- Modify: `main/app_diagnostics.c`, `main/app_pm.c`, `main/include/app.h`
- Test: `tests/test_build_config.ps1`

- [ ] Add failing static checks for custom metric registration, PM percentage getter and full mode telemetry keys.
- [ ] Register and sample the selected Variables and Metrics using only prefixed keys and metadata-v1.0 functions.
- [ ] Return the latest PM percentage without calling unsafe APIs from a sleep callback.
- [ ] Run the check and verify it passes.

### Task 3: Build and verify the deliverable

**Files:**
- Verify: `tests/test_model.c`, `build/smart_light_project-v1.1.1.zip`

- [ ] Run the build configuration test and host model test.
- [ ] Build with ESP-IDF 5.4.4 and verify firmware fits both OTA partitions.
- [ ] Confirm the generated Insights ZIP name matches version `1.1.1`.
- [ ] Flash/monitor only when COM4 is free; verify Insight registration and sampled telemetry logs.
