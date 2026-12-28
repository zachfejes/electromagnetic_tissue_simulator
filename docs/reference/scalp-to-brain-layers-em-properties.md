# Scalp-to-brain layers: electromagnetic properties (assessment)

This note assesses the workbook [`scalp-to-brain-layers-em-properties.xlsx`](scalp-to-brain-layers-em-properties.xlsx), which lists material properties for 14 tissue layers from the scalp down to the brain's white matter. It is reference material: no build step or test reads it (D-128).

The library is general (D-1). This is the first tissue set the owner worked through and a likely early use case, but the simulator isn't limited to these tissues or to this data.

Assessed on 2026-12-15, against the milestone 2 material design (D-119 to D-127).

## What the workbook contains

| Sheet | Contents |
|---|---|
| **Layers** | One row per layer, outer to inner: skin, subcutaneous tissue, galea, loose areolar tissue, pericranium, outer table, diploë, inner table, dura, arachnoid, CSF, pia, grey matter, white matter. For each layer it gives: <ul><li>typical thickness at the top of the head;</li><li>the tissue model used, including surrogates where no data exist;</li><li>μr;</li><li>a low-frequency (DC to a few kHz) σ;</li><li>εr and σ at 1 MHz, 128 MHz, 900 MHz and 2.45 GHz;</li><li>thermal properties (ρ, c, k, diffusivity, perfusion, metabolic heat), with sources and notes.</li></ul> |
| **Cole-Cole calculator** | Gabriel's four-term Cole-Cole parameters (14 per tissue model) for nine tissue models, and spreadsheet formulas giving εr and σ at a frequency entered by the user. |
| **Model notes** | The Cole-Cole equation, and the limits of the data: frequency range, low-frequency reliability, source tissue, temperature, isotropy, skin, surrogates, variability. Also the bioheat use of the thermal columns. |
| **Sources & method** | 39 references and the method behind each column. |

The Cole-Cole model used is

ε̂(ω) = ε∞ + Σₙ₌₁⁴ Δεₙ / (1 + (jωτₙ)^(1−αₙ)) + σᵢ / (jωε₀),

which gives εr = Re ε̂ and σ = −ωε₀ Im ε̂.

## Checks performed

All checks were run with a short Python script that reads the workbook.

- **Model parameters.** The Cole-Cole parameters of seven of the nine tissue models (dry skin, fat, tendon, cortical bone, cancellous bone, grey matter, white matter) match Table 1 of Gabriel, Lau & Gabriel (1996, Part III, p. 2291) to the table's rounding; the workbook's fat is Gabriel's "fat (not infiltrated)". Dura and CSF are not in Part III. All nine, dura and CSF included, match Appendix C of Gabriel's final report (*Compilation of the dielectric properties of body tissues at RF and microwave frequencies*, February 1996), in all fourteen parameters to the report's four printed figures. That report also explains the workbook's extra digits (τ₁ = 7.958 ps where Part III prints 7.96) and its dry-skin α₃ = α₄ = 0.2, which Part III leaves blank (both terms have Δε = 0, so neither matters). The workbook's other Gabriel report of 1996, the interim one (AL/OE-TR-1996-0004), has neither dura nor CSF as a four-term model. (Re-checked against the paper and the reports on 2026-12-28; the first check, on 2026-12-15, compared all nine with remembered values, D-170.)
- **Low-frequency column.** The seven values the workbook takes from McCann et al. (2019) match the paper's weighted means (abstract and Table 3, p. 832): scalp 0.41, outer compact bone 0.005, spongiform bone 0.048, inner compact bone 0.007, CSF 1.71, grey matter 0.47 and white matter 0.22 S/m. (For the spongiform layer the paper's Table 3 gives 0.0497 and its abstract 0.048; the workbook uses the abstract's.) The fat, tendon and dura values (0.04, 0.3 and 0.5 S/m) match Table 1 of Gabriel's final report, *Estimates of the conductivity of body tissues below 100 Hz at body temperature* (report p. 14), which the workbook cites as "Gabriel 1996, Table 1 (<100 Hz)". The report calls them estimates "from this study mitigated by literature values" (p. 13), and warns that its own measurements below 1 kHz may be undercorrected for electrode polarisation by up to a factor of two (p. 6).
- **RF columns.** εr and σ were recomputed independently from those parameters at 1 MHz, 128 MHz, 900 MHz and 2.45 GHz for every layer. Every value agrees with the Layers sheet to within 2%, a difference consistent with rounding. The largest deviations are 1.8% for skin and 1.5% for cortical bone.
- **Thermal arithmetic.** The perfusion conversion for the galea and pericranium (4830 W/m³/°C, which gives 63 mL/min/kg) and the metabolic heat for bone and brain (W/kg × ρ) are correct.
- **Constant.** The calculator uses the CODATA 2018 value ε₀ = 8.8541878128 × 10⁻¹² F/m; the library uses CODATA 2022 (D-119). The relative difference, 7 × 10⁻¹⁰, is negligible.

## How the data maps onto the material model

| Workbook | Library (D-119 to D-124) |
|---|---|
| μr = 1 for every tissue | μᵣ = identity tensor |
| Low-frequency σ (one value from DC to a few kHz) | a constant model; static and steady-current solves need exactly this |
| Cole-Cole parameters | a formula: one parameter set gives both εr(f) and σ(f) |
| εr and σ at four RF frequencies | possible as a frequency table, but four points over three decades are too sparse; prefer the Cole-Cole formula |
| Temperature notes (data at 37 °C; about +1.5 to +2 %/°C in σ at low frequency) | a formula, σ(T) = σ₃₇ (1 + α (T − 310.15 K)); the workbook uses °C, the library K |
| Layer thicknesses | not material data; they map directly onto the box generator's layers (D-79) for a flat "head slab" test geometry |
| Thermal properties | not used: temperature is an input (D-16); relevant to a future bioheat solver |

The material design needs no change to represent this data.

## Issues

In order of importance.

### 1. Displacement current is not negligible at tissue frequencies

D-2 models low-frequency fields without displacement current. The ratio of displacement to conduction current, ωε₀εᵣ/σ, computed from the workbook's Cole-Cole parameters, is:

| Tissue model | 100 Hz | 1 kHz | 10 kHz | 100 kHz | 1 MHz |
|---|---|---|---|---|---|
| Skin (dry) | 0.03 | 0.32 | **3.1** | **13.8** | **4.2** |
| Fat | 0.12 | 0.06 | 0.03 | 0.02 | 0.06 |
| Tendon | 0.22 | 0.04 | 0.01 | 0.01 | 0.02 |
| Bone, cortical | 0.00 | 0.01 | 0.01 | 0.06 | 0.33 |
| Bone, cancellous | 0.02 | 0.01 | 0.01 | 0.03 | 0.15 |
| Dura | 0.00 | 0.00 | 0.00 | 0.00 | 0.03 |
| CSF | 0.00 | 0.00 | 0.00 | 0.00 | 0.00 |
| Brain, grey matter | 0.24 | 0.09 | 0.11 | 0.13 | 0.29 |
| Brain, white matter | 0.16 | 0.06 | 0.10 | 0.14 | 0.26 |

The 100 Hz column relies on the model's slowest term (α dispersion), which is contested (see issue 2). From about 1 kHz upward, though:
- capacitive current is a 10–30% effect in brain and bone;
- it dominates in dry skin.

So tissue solves in this range need the complex conductivity σ + jωε₀εᵣ, which is a change to the formulation, not to the materials. This is open question **Displacement current in tissue** in `PROJECT.md`.

**The RF columns are outside v1 entirely.** The wavelength in tissue is λ = c / (f √εᵣ):

| Frequency | λ in grey matter | Compared with a head (about 20 cm) |
|---|---|---|
| 128 MHz | about 27 cm | comparable to the head |
| 900 MHz | about 4.6 cm | well below the head |

The quasi-static approximation needs the model to be much smaller than the wavelength, so these frequencies need full-wave methods (Future ideas).

### 2. The two data sources disagree at low frequency

The low-frequency column mostly comes from a meta-analysis of measurements (McCann et al. 2019, Table 3). The RF columns come from the Gabriel model. They disagree strongly:

| Layer | Low-freq column (S/m) | Cole-Cole at 10 Hz (S/m) | Cole-Cole at 1 MHz (S/m) |
|---|---|---|---|
| Skin | 0.41 | 0.0002 | 0.013 |
| Grey matter | 0.47 | 0.028 | 0.163 |
| White matter | 0.22 | 0.028 | 0.102 |
| CSF | 1.71 | 2.0 | 2.0 |
| Cortical bone (outer table) | 0.005 | 0.020 | 0.024 |

The workbook acknowledges this. Gabriel et al. say their model "can be used with confidence for frequencies above 1 MHz" and with caution below (Part III, p. 2292), so the workbook uses measured values for DC to about 1 kHz, the range McCann's meta-analysis covers (0 to 1005 Hz, p. 832). That choice is reasonable, but:
- **Don't combine the two sources in one frequency table.** Grey matter would fall from 0.47 S/m to 0.163 S/m as frequency rises, while the conductivity of real tissue rises with frequency through each dispersion.
- **Pick one source for each frequency regime:**
  - measured constants for DC to about 1 kHz;
  - the Cole-Cole model from about 1 MHz.
- **Between about 1 kHz and 1 MHz** the workbook offers no data you can trust.

### 3. The layered scalp is about 6× too resistive

The low-frequency σ for "skin" (0.41 S/m) is McCann's scalp value, the weighted mean for the whole scalp compartment, which McCann et al. define as skin, fat and muscle (p. 827), measured together. The other scalp layers then get their own surrogate values on top. Treating the five scalp layers as resistors in series, which is the path current takes through the scalp, the effective conductivity is

σ_eff = Σ tᵢ / Σ (tᵢ / σᵢ) = 5.6 mm / 82.1 mm·m/S ≈ 0.068 S/m,

against the measured 0.41 S/m for the same tissue. The fat surrogates dominate the sum: subcutaneous tissue and loose areolar tissue at 0.04 S/m. Low-frequency models built from the five layers would block too much current at the scalp.

The skull is consistent: the outer table, diploë and inner table in series give 0.0145 S/m, against the whole-skull value of 0.02 S/m.

**For low-frequency work, model the scalp as one compartment at 0.41 S/m.** That's how it was measured.

### 4. Anisotropy is noted but not quantified

White matter, skull, galea and dura are flagged as anisotropic, but every value is an isotropic average.
- **In a flat layered slab**, the skull's anisotropy (conduction along the bone versus through it) has fixed directions. A global-frame tensor can represent it (D-122).
- **In a real head** the directions vary from element to element: the skull curves, and white-matter fibre tracts come from diffusion MRI. That needs anisotropy oriented per element (open question **Per-element anisotropy**).
- **The workbook would also need anisotropy ratios.** About 10:1 (along to across) is commonly used in head models for white matter and for skull (tangential to radial). For white matter, Tuch et al. (2001, p. 11697, reviewed in full) report conductivity anisotropy "on the order of ten", citing Nicholson (1965) [secondary, via Tuch]; the skull figure hasn't been checked against a source (D-171). McCann et al.'s pooled weighted means for white matter perpendicular and parallel to the fibres are nearly equal (0.12 S/m each, Table 3), but the paper notes they come from different studies and don't measure the anisotropy itself (p. 846).

### 5. Some layers are too thin to mesh separately

Pia (0.01 mm), arachnoid (0.03 mm), pericranium (0.3 mm), galea and loose areolar tissue (0.5 mm each) and dura (0.5 mm) are thin. A layer needs at least one element through its thickness, so meshing each one separately forces either tiny elements or badly shaped ones. Head models usually merge layers into five to seven compartments:
- scalp;
- outer table, diploë and inner table (or one skull compartment);
- CSF with the meninges;
- grey matter;
- white matter.

The workbook's notes say the same for the arachnoid, pia and loose areolar tissue.

### 6. Smaller points

- **Surrogates.** Six layers have no data of their own and borrow fat, tendon or dura values. For the subcutaneous layer the notes say the true εr and σ are likely higher than fat's.
- **Temperature.** All data are at 37 °C. One temperature source gives an impedance coefficient (−1.56 %/°C), which corresponds to roughly +1.6 %/°C in conductivity. Above about 40 °C tissue changes irreversibly, so a linear coefficient no longer applies.
- **Skin choice.** "Skin (dry)" is used. Under gel or saline electrodes, Gabriel's "skin (wet)" set differs strongly below about 1 MHz.
- **Variability.** Published values for the same tissue often differ by tens of percent; skull varies most. Treat every value as typical, not subject-specific.

## Recommendations for using this data

1. **For static and steady-current solves (milestones 3 and 4):**
   - use the low-frequency column as constants;
   - use a single scalp compartment at 0.41 S/m;
   - merge the thin layers;
   - use μᵣ = 1;
   - take εᵣ from the Cole-Cole model at the lowest frequency of interest if a solve needs it; electrostatics in conductors is dominated by σ.
2. **For time-harmonic solves above about 1 kHz:** use the Cole-Cole formula for εr(f) and σ(f), and only once the formulation includes displacement current (open question **Displacement current in tissue**).
3. **Keep RF work (128 MHz and up) for a full-wave solver.**
4. **Temperature:** apply a coefficient formula around 37 °C (310.15 K) for low-frequency σ, and keep within the range the coefficient was measured over (about 20 to 40 °C).
5. **Thickness:** use a typical-head slab built with the box generator as a test geometry, with merged compartments.

## Related open questions in PROJECT.md

- Displacement current in tissue.
- Per-element anisotropy.
- Built-in tissue models in scenario files (Cole-Cole and temperature coefficient).
