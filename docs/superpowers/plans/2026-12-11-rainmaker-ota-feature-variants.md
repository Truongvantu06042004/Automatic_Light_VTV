# RainMaker OTA Feature Variants Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build three secure RainMaker OTA images whose device controls vary predictably by firmware version and are restored by returning to the full image.

**Architecture:** A pure feature-policy module maps the app-description version to the Brightness and Colour capabilities. `app_cloud.c` uses this policy before registering RainMaker params and before reporting state. CMake limits selectable versions and embeds the requested version in the image. A PowerShell helper builds each version into a separate directory and collects raw OTA binaries.

**Tech Stack:** ESP-IDF 5.4.4, C11, ESP RainMaker OTA topics/HTTPS, CMake, PowerShell, host CMake tests.

**Spec:** `docs/superpowers/specs/2026-12-11-rainmaker-ota-feature-variants-design.md`

## Global Constraints

- Versions are exactly `1.1.6`, `1.1.7`, and `1.1.8`.
- Do not disable RainMaker project-name validation, TLS, rollback, or secure-version validation.
- Preserve existing NVS settings and physical local controls.
- `1.1.7` omits Brightness; `1.1.8` omits both Hue and Saturation.

## Review Focus

- An unsupported CMake version must fail at configure time rather than create an ambiguous image.
- `1.1.7` must not dereference or report an unregistered Brightness parameter.
- `1.1.8` must omit both parts of the colour control, not only Hue.
- A valid `1.1.6` image after `1.1.8` must register all three controls again.
- The image size must remain below the `0x1e0000` OTA partition capacity.

### Task 1: Test and implement the version capability policy

**Files:**
- Create: `main/include/app_feature_policy.h`
- Create: `main/app_feature_policy.c`
- Modify: `tests/test_model.c`
- Modify: `tests/CMakeLists.txt`

**Interfaces:**
- Produces: `bool sl_ota_features_for_version(const char *version, sl_ota_features_t *out)`.
- Produces: `sl_ota_features_t` with boolean `brightness` and `colour` fields.

- [x] **Step 1: Write failing host tests** for `1.1.6`, `1.1.7`, `1.1.8`, and an unsupported version.
- [x] **Step 2: Run the host test** and verify the policy symbol is missing.
- [x] **Step 3: Implement the minimal pure version policy** with the exact table from the spec.
- [x] **Step 4: Re-run host tests** and verify all policy and existing model tests pass.

### Task 2: Make RainMaker schema version-aware

**Files:**
- Modify: `main/app_cloud.c`
- Modify: `main/app_main.c`
- Modify: `main/app_ota.c`
- Modify: `main/include/app.h`

**Interfaces:**
- Consumes: `sl_ota_features_for_version()` from Task 1.
- Produces: `app_ota_get_features()` and `app_ota_log_firmware_identity()` for startup and cloud initialization.

- [x] **Step 1: Add integration assertions** to the configuration test for all expected version/capability branches.
- [x] **Step 2: Implement capability lookup from the embedded `esp_app_desc_t` version** and fail cloud initialization for unsupported images.
- [x] **Step 3: Conditionally create and synchronise Brightness, Hue, and Saturation RainMaker parameters.**
- [x] **Step 4: Register an OTA event handler** that logs start, progress, completion, rejection, and failure.
- [x] **Step 5: Run host/configuration tests.**

### Task 3: Build configuration, image generation, and user documentation

**Files:**
- Modify: `CMakeLists.txt`
- Create: `build_ota_variants.ps1`
- Modify: `README.md`
- Modify: `tests/test_build_config.ps1`

- [x] **Step 1: Add failing configuration checks** for the supported version set and per-image feature mapping.
- [x] **Step 2: Add the `SL_OTA_DEMO_VERSION` CMake cache variable** and reject other values at configure time.
- [x] **Step 3: Add the build script** to generate and name all three `.bin` files from independent build directories.
- [x] **Step 4: Document dashboard upload/job order, OTA rollback to 1.1.6, expected app UI, and QR compatibility.**
- [x] **Step 5: Build all three images and inspect their embedded application descriptions and sizes.**
