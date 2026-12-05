# Grafana panel: Elburg outside temperature

Open your home monitoring dashboard.

Add a **Time series** panel named **Buitentemperatuur Elburg** with unit
**Temperature / Celsius (°C)** and this Flux query:

```flux
from(bucket: "home")
  |> range(start: v.timeRangeStart, stop: v.timeRangeStop)
  |> filter(fn: (r) => r._measurement == "temperature")
  |> filter(fn: (r) => r._field == "value")
  |> filter(fn: (r) => r.sensor == "elburg_outside")
  |> aggregateWindow(every: v.windowPeriod, fn: mean, createEmpty: false)
  |> yield(name: "Buitentemperatuur Elburg")
```

The collector stores the series as:

```text
temperature,sensor=elburg_outside,source=open_meteo value=<degrees Celsius>
```

Open-Meteo current conditions are model data for Elburg's coordinates, not a
physical weather station installed at the address. The collector requests a new
value every ten minutes. An API failure does not interrupt the local 1-Wire
temperature collection.
