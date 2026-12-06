# Wall-panel firmware changelog

## 2026-12-06

- Align the five main pages to a common card start and bottom inset. Use even gutters between Home rows and align app controls with their card artwork.

- Move main-page navigation to arrows in the top bar and group the sleep and Wi-Fi controls beside them. Remove the bottom page indicators and swipe navigation.

- Arrange the Home lighting and individual heat-pump controls in two columns. Show heat-pump usage and solar production on the bottom row.
- Add a solar icon, configurable InfluxDB source, and four solar history tabs.

- Give Verbruik, indoor temperature and heat-pump history a shared warm brown layout and four tabs for 3 hours, 24 hours, 7 days and 30 days.

- Plot supply and return history for both heat pumps. Use a five-minute freshness window when counting active pumps.
- Use live heat-pump meter readings for Verbruik history when the configured energy series is unavailable.
- Add a USB regression check for page navigation, touch targets, and live history coverage.
- Add glyphs for delta and Dutch letters with a diaeresis where the UI uses them.

- Show live supply, return, delta and power for both heat pumps. Count pumps above 300 W as active and treat readings older than 15 minutes as unavailable.

- Align the header controls, giving the Home power button more space beside Wi-Fi.

- Replace the home chart with Woonkamer and Kantoor light controls. The lamp detail screen can save a room on this panel when a lamp name does not identify it.

- Add a power button next to Wi-Fi on the main pages. Touch the screen to restore the backlight without activating the underlying control.

- Remove the red, yellow, and blue lamp-detail presets. Keep brightness and white-temperature controls.

- Label humidity and wind explicitly on the weather page.

- Start and refresh the group white-to-warm slider from the lamps’ reported white temperatures. Keep its position steady while dragging.

- Tap a lamp’s power slider to toggle it, or drag to choose a state. Gestures that start on the slider suppress page swipes.

- Added the Elburg weather page with current conditions, six hourly forecasts, and five upcoming days. Open it from the outdoor-temperature tile or swipe to it before Settings.

- Show the current local date on the dashboard using the synchronized clock.

- Route the ONX Matter build’s USB diagnostics through the board’s WCH UART bridge. The JC release continues to use native USB Serial/JTAG.

## 2026-12-05

- Added the Matter release target for ONX3248G035 with the same IKEA lighting controls and USB screenshots as JC3248W535. Added a shared build check for both boards.

- Prepared both board targets for source checkout builds with credentials supplied through local files or on the panel. Matter commissioning uses saved or explicitly configured local peer IDs.

- Consolidated temperature and energy history reads into a shared InfluxDB query path. The sources, filters, time ranges, and graph alignment are unchanged.
- Added firmware-specific coding and verification guidelines adapted from Sonnar.
