# RainMaker OTA Feature Variants Design

## Intent

Provide three Smart Light firmware images for a classroom OTA demonstration. The phone must visibly receive a changed device schema after each update, while the saved light settings and all local hardware functions remain intact.

## Versions and expected phone controls

| Firmware version | Brightness control | Hue and Saturation controls |
| --- | --- | --- |
| `1.1.6` | Present | Present |
| `1.1.7` | Intentionally absent | Present |
| `1.1.8` | Present | Intentionally absent |

Updating back to `1.1.6` must re-register every missing RainMaker parameter. The project name remains `smart_light_project` for every image so RainMaker's image-header validation continues to protect against a wrong project image.

## Goals

- Keep the existing dual OTA partition table, HTTPS OTA, rollback handling, and persisted NVS settings.
- Use a firmware version as the sole selector for the application-visible feature set.
- Remove controls by not registering the corresponding RainMaker parameters. This makes the cloud node configuration and the TVT RainMaker device screen accurately match each version.
- Produce three uniquely named `.bin` images using separate build directories.
- Verify the existing Android app can scan the firmware's standard RainMaker provisioning QR payload.

## Non-goals

- Do not delete the brightness or colour values from persisted settings.
- Do not remove physical potentiometer, LDR, OLED, button, schedule, Insights, or local control behaviour.
- Do not change the TVT RainMaker Android source solely for this OTA demonstration.

## Approaches considered

1. **Compile-time feature flags in each firmware image.** Small but duplicates the version-to-feature decision between CMake and application code.
2. **A pure version policy shared by firmware and host tests (selected).** `CMakeLists.txt` only selects one of the supported app versions; a small policy module maps that version to capabilities at runtime. It keeps the `if/else per version` requirement explicit and permits a host test for all three mappings.
3. **Delete light functions in each variant.** Rejected because returning to the full image could leave the demo's state unnecessarily changed and this is not what the RainMaker app schema demonstration needs.

## Constraints and decisions

- The currently deployed full-feature image is `1.1.6`, so this remains the baseline instead of introducing an unrelated `1.0.0` series.
- The first update is `1.1.7` and hides only `Brightness`.
- The second update is `1.1.8` and hides both standard colour inputs, `Hue` and `Saturation`.
- RainMaker's default version check rejects only an image with the same version, not a lower version. Therefore `1.1.8 -> 1.1.6` is valid; security checks and project-name checking remain enabled.
- The firmware is configured for BLE provisioning, Security 1 and RainMaker QR v1. The existing TVT RainMaker app is configured for the same public RainMaker cloud and includes QR/BLE/Security-1 provisioning code, so no app-source change is required.

## Acceptance criteria

- A host test proves all three known versions map to the expected capabilities and an unknown version is rejected.
- Each image builds under ESP-IDF 5.4.4 and fits the smallest OTA partition.
- On the TVT RainMaker Light screen: `1.1.7` has no Brightness widget, `1.1.8` has no Hue/Saturation widgets, and `1.1.6` restores all three.
- The firmware monitor identifies its version and enabled capability set at startup, and emits clear OTA progress/status logs.
