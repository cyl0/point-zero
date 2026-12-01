# POINT ZERO

Adds custom **1.0–12.9 difficulty ratings** and **letter tiers** to IIDX song badges and LEVEL folders.

Includes 10,000+ custom ratings modelled from e-amusement data across SP and DP, plus community tables like CPI, IRT, SNJ and ereter.

Enable a tier file with `rating-file-sp` or `rating-file-dp` in `point-zero.conf`. To use that file as the reference, set the matching `scale-reference-sp` or `scale-reference-dp` to the same path. Step Up covers SP and DP. The SP☆12 normal-clear and hard-clear tables cover SP. The selected tier file supplies the primary grades. For missing charts, other enabled files are tried last listed first. With affine adaptation, both numeric scores and ordered tiers can estimate a grade from overlap with the selected table at the same stock level and style. A tier file supplies its own letter when a mapping is unavailable. Charts without a grade show their stock level and stay in LEVEL ALL.

Numeric packs can declare a floor or ceiling in `scale.censoring`. By default, a capped value displays on its own scale and yields to another pack when converting scales. Set `decensor-sp=true` or `decensor-dp=true` to use the first lower-priority uncapped rating strictly beyond that bound on the display scale. If none qualifies, the bound is kept on its own scale or converted with a valid affine fit.

A tier file lists the letters it uses, easiest first within each stock level. Chart keys are the same as in numeric packs. For example, this rates V SPA as C and V DPA as A.

```json
{
  "format": "iidx-tier-ratings",
  "version": 1,
  "scale": { "tiers": ["D", "C", "B", "A"] },
  "songs": { "5021": { "SPA": "C", "DPA": "A" } }
}
```

## Install

1. Extract `point-zero.zip` into `contents/modules/`.
2. Add `point-zero.dll` to Spice config’s Inject DLL Hooks (`-k`) list.

Press **keypad 8** at song select to toggle ON / OFF. Enable optional ratings and other settings in `point-zero.conf`.

![POINT ZERO toggling decimal difficulty ratings and LEVEL folders in song select](docs/images/point-zero-demo.gif)
