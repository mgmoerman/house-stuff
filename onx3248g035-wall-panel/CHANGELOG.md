# Wall-panel firmware changelog

## 2026-12-05

- Prepared both board targets for source checkout builds with credentials supplied through local files or on the panel. Matter commissioning uses saved or explicitly configured local peer IDs.

- Consolidated temperature and energy history reads into a shared InfluxDB query path. The sources, filters, time ranges, and graph alignment are unchanged.
- Added firmware-specific coding and verification guidelines adapted from Sonnar.
