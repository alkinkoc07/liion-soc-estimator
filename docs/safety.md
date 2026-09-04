# Safety Notes

> **Lithium-ion packs store a lot of energy and fail dangerously.** A shorted
> pack, an over-charged cell, or charging a cold cell can cause fire or
> venting. This project is a **monitoring / estimation** exercise. It is not
> a battery management system, it provides no protection, and none of it has
> been tested on hardware by the author.

## This firmware does NOT

* disconnect the pack, open a contactor, or turn off a FET;
* limit charge or discharge current;
* balance cells;
* protect against short circuit, over-current, or thermal runaway.

`faults.c` only raises flags in telemetry and latches them in software.

## A real pack needs, independently of this MCU

- [ ] A **fuse** in the pack, sized below the weakest link.
- [ ] Dedicated **over-voltage / under-voltage** protection per cell
      (protection IC or AFE with comparator outputs).
- [ ] **Over-current / short-circuit** protection (protection FETs or a
      contactor with fast trip).
- [ ] A **charger** that enforces the correct CC-CV profile and per-cell
      limits — do not rely on pack-level voltage alone.
- [ ] **Cell balancing** (the estimator assumes cells stay reasonably
      matched; it does not balance them).
- [ ] Charge **inhibited below 0 °C** in hardware, not just flagged.
- [ ] A safe **enclosure** and a way to isolate the pack.

## Bench bring-up

1. Use a **current-limited** bench supply and a lab **electronic load**, not
   a real charger, for first tests. Set limits conservatively.
2. Bring up **one cell or a low-voltage mock divider first** to check the
   ADC scaling and the mux mapping before connecting a full pack.
3. Keep the pack in a fireproof container (LiPo bag / ammo can) during
   testing.
4. Never leave a charging pack unattended.
5. Verify the current **sign** (charge positive, discharge negative) and the
   per-cell **mux mapping** before trusting any SoC or fault output.

## Scope

The electrical protection hardware, the charger, the contactor/FET drive,
and the mechanical/thermal design are **out of scope** for this repository.
It covers only the firmware estimation logic, the analysis tools, and the
documentation of assumptions.
