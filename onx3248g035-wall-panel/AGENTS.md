# Wall-panel firmware guidelines

- Preserve existing behavior unless the task calls for a change. Check the actual code and supported entry points before diagnosing a bug.
- Reuse existing ESP-IDF, Arduino, LVGL, and Matter APIs. Prefer small standalone functions and plain data structures for application logic. Use clear intermediate values and control flow. Keep unrelated formatting or moves out of logic changes.
- Keep each user flow on one canonical path. When deliberately replacing an entry point, check its callers and resolve compatibility before removing it.
- Reuse the existing UI styles and controls. Keep buttons consistent within a page, theme primary actions, and use red for destructive actions. Fix overflow with layout or measured text width. Check English, Dutch, and longer labels when changing a layout.
- Treat visual consistency as a release requirement. Use the same card start
  below the header, side margins, row and column gutters, and bottom inset
  across the main pages. Fit the layout to the available display height and
  align icons, labels, values, and touch targets to their cards. Compare
  on-device screenshots of all main pages at native resolution after a layout
  change. Check actual pixel gaps and alignment, including with long labels
  and large or missing readings.
- Review changes to InfluxDB schemas, bucket names, and stored-data migrations with the user before applying them. Use supported application flows for data corrections and keep private tokens out of source control and logs.
- Reserve internal RAM for Wi-Fi and hardware-sensitive allocations. Use PSRAM for application buffers and stacks where supported. Verify memory headroom with Wi-Fi, Matter, and HTTPS active after changes that increase runtime load.
- Work on a descriptive task branch. Keep one coherent change per pull request and retain remote branches after merging unless asked to delete them.
- When changing a feature, check the board variants and the affected surfaces, such as touch controls, remote management, and data integrations. Keep associated settings, documentation, and integration examples in sync with the canonical implementation.
- Build affected firmware targets locally. Record the date and scope of code changes at the top of `CHANGELOG.md` and check those files together before reporting completion. For user-facing changes, verify the affected device and interface and report the checks actually performed. Deploy when the user asks.

- Keep ONX3248G035 and JC3248W535 release features in the shared Matter application. Use board conditionals for hardware differences. Run `scripts/build-matter-panels.sh` for firmware changes and verify affected behavior on both boards before release.

- Run `scripts/check-panel.py <usb-port> --live-data` on each connected,
  provisioned panel after firmware changes. Investigate failures before release.
  The USB suite checks touch navigation and history coverage. Use the README
  release checklist for hardware gestures, live integrations and controls with
  side effects. Record any cases that could not be exercised on either board.
