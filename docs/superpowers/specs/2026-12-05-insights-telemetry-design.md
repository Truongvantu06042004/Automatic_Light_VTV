# Smart Light Insights Telemetry Design

## Intent

Make ESP Insights useful for demonstrating the Smart Light project: current
state must be visible in Variables, history must appear in Metrics, and each
firmware image must have a matching upload package for readable diagnostics.

## Scope

- Preserve RainMaker, OTA, Manual/Auto control, hardware buttons and local
  operation.
- Expose the complete Smart Light state: LED power/colour/brightness, Manual
  potentiometer state, Auto/LDR state, timer/schedule/time state, Wi-Fi and
  storage health, OTA progress, controller health and light-sleep percentage.
- Send time-series metrics for values meaningful on a graph.
- Bump the application version to `1.1.1` and build the matching Insights ZIP.

## Non-goals

- Old dashboard logs and reboot counts are historical cloud data and cannot be
  erased by firmware.
- No fake errors, metrics, or sensor values will be generated merely to make a
  graph appear.

## Approaches considered

1. Keep the ten existing variables: insufficient for the requested project
   modes and produces no custom metrics.
2. Replace built-in Insights telemetry: would lose useful Wi-Fi, IP and heap
   diagnostics already supplied by Espressif.
3. **Selected:** retain built-ins and add prefixed Smart Light telemetry,
   enlarging metadata capacity so both coexist. This gives a complete project
   demo without modifying the Insights component itself.

## Design decisions

- Increase Variables capacity to 48 and Metrics capacity to 32. Enable the
  advanced built-in network variables; the expected metadata count remains
  below these limits.
- Register 26 application Variables under `Smart Light.*` paths and sample
  them every configured diagnostics interval.
- Register seven application Metrics: actual brightness, potentiometer,
  ambient percentage, LDR raw value, countdown seconds, Wi-Fi RSSI and recent
  light-sleep percentage.
- Use `sl_`-prefixed unique keys to avoid collisions with built-in telemetry.
- Export light-sleep percentage from the power-management monitor without
  changing sleep policy.
- The dashboard must receive the generated
  `build/smart_light_project-v1.1.1.zip`; only that package can decode logs
  from firmware `1.1.1` correctly.
