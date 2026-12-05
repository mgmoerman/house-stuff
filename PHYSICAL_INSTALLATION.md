# Raspberry Pi control of two Panasonic Aquarea G-series heat pumps

Applies to **WH-MDC06G3E5** and **WH-MDC09G3E5**. This guide controls only the
Panasonic external ON/OFF input. It does not switch mains power to either heat
pump.

## Safety boundary

The Panasonic service manual says work behind the screwed front plate is for an
authorised/licensed electrician or qualified service person. The outdoor unit
contains mains voltage and capacitors that can remain charged after isolation.
Have the final heat-pump termination and dead-testing done by such a person.

- Isolate **all supplies** to each heat pump, lock them off, and verify dead.
- Never switch the heat pump's mains supply as the control method.
- Never connect Raspberry Pi 3.3 V, 5 V or GND to Panasonic terminals 17 or 18.
- Never join the terminal-17/18 circuits of the two heat pumps together.
- Keep the Raspberry Pi/relay box indoors in a dry enclosure.
- Treat the Panasonic terminal compartment as hazardous even though 17–18 is a
  low-voltage sensing circuit; mains terminals are present nearby.

## What terminals 17 and 18 do

Each heat pump has a factory jumper between **17 (External Controller)** and
**18 (External Controller)**.

| Contact across 17–18 | Panasonic state |
|---|---|
| Closed | External permission ON; the heat pump may run according to its own controller |
| Open | External permission OFF; unit stops and the controller shows `EXT SW OFF` |

Opening the contact is a request to stop, not removal of power. The manual's
circuit diagram shows its own 5/12 V sensing/optocoupler circuit behind 17–18.
Use only a **potential-free/dry mechanical contact**.

The manual specifies for this input:

- one-pole switch with at least **3.0 mm contact gap**;
- CE-compliant switching component;
- operating current below 3 A RMS;
- two-core cable, each conductor at least **0.5 mm²**, double-insulated
  PVC-sheathed or polychloroprene-sheathed;
- maximum cable length **20 m**;
- strip length **10 ± 1 mm**, no loose strands, conductor fully inserted;
- at least **5 mm** spacing between conductors at the terminal-board entry.

The 3 mm requirement is the reason not to assume that a cheap hobby relay board
is compliant. Its data sheet must explicitly meet the required contact opening,
or the switching device should be selected by the electrician.

## Functional wiring diagram

```text
RASPBERRY PI / DRY INDOOR ENCLOSURE

  physical pin 11, BCM17 ──> driver channel 1 ──> relay K1 coil
  physical pin 13, BCM27 ──> driver channel 2 ──> relay K2 coil
  physical pin 2 or 4, +5V ────────────────> driver/relay supply (*)
  physical pin 6, GND ────────────────────> driver ground (*)

  K1 isolated contact                          6 kW PANASONIC
  K1 COM ───────────────────────────────────── terminal 17
  K1 NC  ───────────────────────────────────── terminal 18
             remove the original 17–18 jumper

  K2 isolated contact                          9 kW PANASONIC
  K2 COM ───────────────────────────────────── terminal 17
  K2 NC  ───────────────────────────────────── terminal 18
             remove the original 17–18 jumper

  (*) Exact supply wiring depends on the selected driver. A separately fused,
      regulated relay supply is preferable. Never feed a relay coil from GPIO.
```

COM and NC can be reversed electrically because the Panasonic loop is just a
two-wire contact. Keeping the convention above makes fault-finding easier.

## Logic: low, high, energised and safe state

The supplied Python program expects **active-high relay coils**:

| Pi condition | GPIO | Relay coil | COM–NC | Heat pump |
|---|---:|---|---|---|
| Pi booting, stopped or unpowered | LOW/off | de-energised | closed | permitted |
| Normal/cheap electricity | LOW/off | de-energised | closed | permitted |
| Expensive period | HIGH/on | energised | open | `EXT SW OFF` |
| Program/data/sensor failure | LOW/off | de-energised | closed | permitted |

This is the fail-safe arrangement: loss of Pi power or relay power restores
heating permission. It does not protect against a Pi that freezes while GPIO is
HIGH; an independent watchdog relay can be added later if that failure mode must
also be covered.

## Required switching hardware

Use either a professionally assembled two-channel interface or two individual
relay/contactor channels. The complete device must have:

- two **independent** electromechanical dry-contact outputs;
- COM and NC available separately for each channel;
- documented contact opening meeting Panasonic's **3.0 mm** requirement;
- CE compliance and adequate insulation between coil/electronics and contact;
- a 3.3 V-compatible input stage; GPIO must not drive a coil directly;
- active-HIGH inputs or a driver whose logic can be configured active HIGH;
- a defined OFF state during Pi boot, preferably with a 10 kΩ GPIO-to-GND
  pull-down on each channel;
- flyback suppression across every DC relay coil;
- terminals suitable for ferruled conductors and a touch-safe enclosure.

Do **not** use:

- a solid-state relay for 17–18 (leakage and no physical contact gap);
- a MOSFET/open-collector board directly on 17–18;
- a module whose contact COM terminals are internally shared;
- a 5 V-only input connected directly to a Pi GPIO;
- a relay module that energises unexpectedly while the Pi boots;
- relay contacts labelled only NO when NC is not available.

### If building the GPIO driver yourself

One conventional channel is:

```text
BCM17/27 ── 1 kΩ ── base of 2N2222/BC547
                      emitter ── Pi GND
                      collector ── relay coil negative
regulated +5 V ────────────────── relay coil positive

10 kΩ from transistor base to GND
1N400x diode across coil: cathode to +5 V, anode to collector
```

Repeat it independently for the second relay. Check transistor pinout; it varies
by exact part. The selected relay coil current must be within the transistor and
supply ratings. The GPIO is 3.3 V logic and is not 5 V tolerant.

## Bill of materials

- 1 Raspberry Pi with a proper regulated supply and case.
- 1 two-channel driver plus 2 compliant SPDT relays, or 2 compliant integrated
  relay interface modules.
- 1 indoor, touch-safe enclosure with DIN rail or insulated mounting plate.
- 1 fused regulated relay supply if the relay hardware is not safely powered
  from the Pi supply.
- 2 runs of **2 × 0.5 mm² minimum, double-insulated sheathed control cable**;
  one complete run per heat pump, no shared conductor.
- Cable glands sized to the cable outer diameter, strain relief, and labels.
- Bootlace ferrules sized for 0.5 mm² stranded wire, applied with the matching
  ratchet ferrule crimper. Do not tin stranded wire before a screw terminal.
- Small DIN terminal blocks for K1 COM/NC and K2 COM/NC inside the Pi enclosure.
- GPIO female-to-female leads only for an internal prototype; use a fixed
  terminal breakout/HAT for permanent installation.
- Optional: 500 mA–1 A fuse on the relay-coil supply, depending on selected
  hardware; independent hardware watchdog; spare factory jumpers stored and
  labelled.

## Raspberry Pi header connections

With the 40-pin header and the Pi USB/Ethernet connectors facing down:

| Function | BCM name | Physical pin | Goes to |
|---|---|---:|---|
| Pump 1 block command | GPIO17 | 11 | driver input 1 |
| Pump 2 block command | GPIO27 | 13 | driver input 2 |
| Logic/driver ground | GND | 6 | driver GND, if required |
| 5 V supply | 5V | 2 or 4 | relay supply only if the selected interface permits it |

Do not confuse BCM numbering with physical pin numbering. The JSON configuration
uses BCM numbers `17` and `27`.

## Heat-pump termination

Repeat the following for each unit; use K1 for the 6 kW pump and K2 for the 9 kW
pump.

1. With all supplies isolated and verified dead, remove the five mounting screws
   from the right/front cabinet plate. Slide the plate downward to release the
   pawls, then pull it forward. Do not remove covers while energised.
2. Locate the external-device terminal board. Verify the printed terminal
   numbers rather than relying on position. Terminals **13–18** are one terminal
   block; 17–18 are at its end and are labelled External Controller in the
   manual.
3. Photograph and label the original state. Remove only the factory jumper
   between 17 and 18. Do not disturb jumpers 13–14 or any other wiring.
4. Route one dedicated two-core cable through the intended control-cable entry
   using a correctly sized gland/bushing and strain relief. Keep it separated
   from mains wiring and away from the pump body, water and hot/refrigerant pipe.
5. Fit 0.5 mm² ferrules where compatible with the terminal. Prepare 10 ± 1 mm as
   required by the manual. Terminate one core at 17 and the other at 18, fully
   inserted with no exposed copper or loose strands.
6. At the indoor relay enclosure, terminate the two cores on that pump's COM and
   NC contact. Do not connect them to relay VCC, GND, NO or another pump.
7. Perform continuity and isolation checks while power remains off. With the
   relay de-energised, the cable must measure closed end-to-end across 17–18.
   With the relay manually/test energised, it must measure open. Confirm neither
   conductor is connected to Pi GND, protective earth or the other heat pump.
8. Refit all terminal and cabinet covers so the original ingress protection,
   cable clamping and separation are restored before re-energising.

Do not apply the published M4/M5 terminal torque blindly to 17–18 unless the
actual terminal screw size has been positively identified. Use the value for the
installed terminal hardware from the service information or have the technician
set it.

## Commissioning sequence

1. Keep the 9 kW pump disabled in the JSON file. Test only the 6 kW pump first.
2. Before connecting the cable to 17–18, test the relay box with a multimeter:
   boot/off = COM–NC closed; GPIO HIGH = open; shutdown/unplugged = closed.
3. With the pump off and isolated, replace its jumper with the verified dry
   contact and close the cabinet.
4. Re-energise the heat pump with the Pi relay de-energised. It should behave
   exactly as before and must not show `EXT SW OFF`.
5. Run the daemon in dry-run first. Confirm sensor IDs and compare the fetched
   price with the ANWB app.
6. Perform a short supervised live test. Command a block; the relay should
   energise, COM–NC should open and the Panasonic controller should show
   `EXT SW OFF`. Release it and confirm the message clears and normal controller
   permission returns.
7. Test fail-safe behaviour by stopping the service and then removing Pi/relay
   power. In both cases the contact must close and the Panasonic must be
   permitted again.
8. Observe an entire heating cycle, including circulation and restart delay.
   Confirm that domestic hot water and any booster-heater behaviour match your
   installation before allowing unattended operation.
9. Log only for several days, then use short supervised blocks. Verify frost
   protection behaviour before allowing price-based blocking in cold weather.
10. Only after the first circuit is proven should K2 be wired and enabled.

## Important functional limits

- `EXT SW OFF` stops the system when the external contact opens; the manual does
  not establish that every frost-protection function remains active in that
  state. The software therefore releases at low outdoor temperature, but that is
  an added control precaution, not a Panasonic guarantee.
- Closing 17–18 gives permission; it does not force the compressor to start.
- The heat pump's own controller, timers and protection logic remain decisive.
- The input affects the whole unit, not just space heating. Verify domestic-hot-
  water consequences on the actual installation.
- A software maximum block time is not a substitute for validating hydraulic,
  frost and comfort behaviour on site.

## Software setup after wiring

Copy the example configuration, fill in real 1-Wire IDs, and test without GPIO:

```bash
cp aquarea_dynamic.example.json aquarea_dynamic.json
ls -d /sys/bus/w1/devices/28-*
python3 aquarea_dynamic.py --config aquarea_dynamic.json --once --verbose
python3 aquarea_dynamic.py --config aquarea_dynamic.json
```

Only after the electrical tests and dry-run logs are correct:

```bash
python3 aquarea_dynamic.py --config aquarea_dynamic.json --live --verbose
```

The script assumes HIGH = relay energised = COM–NC open. If the chosen hardware
is active LOW, do not simply connect it and hope the software state is correct;
change and test the driver configuration first.

## Source references

- Panasonic service manual, order **PAPAMY1508107CE**, for WH-MDC06G3E5 and
  WH-MDC09G3E5: sections 11.4, 11.4.1, 11.5 and 12.18.
- Raspberry Pi GPIO uses 3.3 V logic; consult the exact Pi model's official
  hardware documentation before attaching a non-Pi-specific interface.
