# Local lighting compensation before native comparison — 2026-12-02

## Task and scope

The owner provided two cropped views of a visible yellow label, describing the
current frame as slightly darker than its reference, and requested implementing
local lighting compensation in the standalone test environment. The crops alone
do not establish that all differences are lighting; no full paired raw frames
or labelled manufacturing defects were supplied for this particular example.

This changes `D:/Pj/CppDetector`, `main / 420c606` plus the current working tree.
It does not deploy or change the main defect-detector service. The pre-existing
dirty `config/config_frames36_52aa31ea.json` remains untouched. The isolated UI
uses `artifacts/mobilenetv2-demo`.

## Decision and implementation

Add an explicit, per-camera **Локальная компенсация освещения** option, default
off. It runs after existing positioning and global mean/contrast normalisation,
before the native min/max-envelope difference and blob/score calculation.
No normal samples or neural model are needed. It can coexist with MobileNetV2;
its corrected diff reduces the anomalies the feature learner needs to inspect.

The standalone adapter supplies a default-empty `PhotometricCorrection` callback
to the imported inspector. `src/inspect/photometric.{h,cpp}` contains the local
implementation; an empty callback preserves the classic numerical path. This is
an intentional standalone extension of `src/production/core/inspector.{h,cpp}`.

1. Use only pixels inside the actual per-inspection mask. Downsample masked gray
   reference/current sums and coverage to a thumbnail with longest side <=192.
   Divide by coverage; excluded pixel values cannot influence the fit.
2. Fit spatially varying `reference = gain * current + bias` using weighted local
   moments. Three robust iterations use Tukey residual weights (cutoff 16 gray
   levels); saturated/near-black thumbnail cells are omitted.
3. Use sliding box sums with a source-coordinate window of `photometric_radius`
   pixels, scaled for the current inspection scale and thumbnail. Smooth final
   gain/bias fields on the thumbnail; gains are limited to 0.88–1.12. At least
   half the baseline local support must remain, with baseline support >0.05.
4. Upsample the fields and correct supported pixels only, bounded by
   `photometric_max_change` **in addition to** existing global normalisation.
   Integer output rounding cannot exceed a fractional configured limit.
5. Continue native spatial tolerances, comparison, component filtering, learning
   and verdict. Positioning and seam measurement still use the original images.

Correction is transactional and never changes the reference, inspected raw frame,
ROI or cached masks. Errors/insufficient evidence retain the original globally
normalised comparison. A `shift_exceeded` result prevents local correction; this
does not add a new guarantee of positioning quality.

The initial Gaussian-moment prototype took about 52 ms on the 384x320 synthetic
fixture and still rejected its shadow: it was too slow and spatially diffuse.
Sliding box moments and small-field smoothing replaced it. This was chosen over
training another network because the requested variation is mild smooth lighting
and the CPU budget is tight. Increasing general sensitivity/tolerance was not
used to obtain the controlled acceptance result.

## Controls and diagnostics

- `photometric_enabled=false`.
- `photometric_max_change=20` gray levels; allowed 1–40.
- `photometric_radius=64` original pixels; allowed 32–192 (local moment window).

These are engineering defaults, not production-calibrated tolerances. Settings
use the existing atomic camera validation/persistence and are camera-specific.
The result's `photometric` snapshot contains status, parameters, stage time,
adjusted/clipped pixel counts, mean/maximum actual correction and mean reference
error before/after. The UI shows these separately from learning diagnostics.
`raw_anomaly_score` retains its existing meaning of before sample learning;
when this option is enabled it is already after photometric correction.

UI: enable **Компенсировать плавную тень перед сравнением**, reinspect the same
frame, compare diagnostics and verdict. Start with a low correction limit; a
larger spatial window follows small local details less closely. No «Дообучить»
action is required for this stage. Existing model/sample controls stay separate.

## Checks and boundaries

Windows Release / MSVC / OpenCV build passed. Controlled checks cover smooth
darkening and brightening, a new black defect on the shadow, erased printed
detail, unchanged classic results after toggling, fractional inspection scale,
masked holes, independence from excluded image values, integer/fractional caps,
insufficient support, out-of-range positioning, atomic settings, restart and
camera isolation. A mild-shadow fixture changes score 100 -> 0 without samples;
its sharp defect and erased print still reject.

HTTP checks pass for shadow acceptance without samples, new defect retention,
correction cap, atomic validation, camera scope, restart and disabling the option
restoring the original rejection. Feature-learning and both existing learning
HTTP suites also pass. The new UI switch/timing diagnostics pass the mock-DOM
startup suite; all eight JS suites pass. Final full native regression after the
cap-rounding adjustment: **26/26 CTest passed**, 66.45 s. Empty-hook classic parity
and the existing MobileNetV2 tests remain covered.

Final CPU timing on Ryzen 5 5600GT, six cores/twelve logical CPUs, single-thread
OpenCV inside each inspector:

| Workload | Median | Maximum |
|---|---:|---:|
| Compensation only, one 780x588 image, 10 warm measured runs | 10.79 ms | 12.29 ms |
| Ten concurrent inspectors, correction off, 20 measured paired batches | 165.96 ms | 174.74 ms |
| Same workload, correction on | 191.94 ms | 213.08 ms |
| Per-camera correction stage inside that concurrent workload | 22.10 ms | 34.96 ms |

Median full-batch overhead was 25.98 ms; this is not a one-camera stage time or a
hard deadline. The synthetic 384x320 mild-shadow unit fixture took 5.92 ms for the
stage, reduced mean gray error from 3.17 to 0.28 and applied at most 9 levels of
extra correction. Final gain/bias settings are engineering choices, not validated
manufacturing limits.

The isolated UI is running on `http://localhost:8081`. Camera 0 retains reference
`f_0000603` and its previous feature-learning setting; only the new photometric
switch was enabled (limit 20, spatial scale 64). Live HTTP smoke confirmed
unchanged reference/sensitivity/feature mode, an OK reference self-comparison
with zero applied correction, and presence of the new controls. Report:
`artifacts/photometric-live-smoke.json`. Refresh the browser to load updated scripts.

Latency reports: `artifacts/photometric-unit.log`,
`artifacts/photometric-benchmark.json`, `artifacts/photometric-ctest.log`.
Reproduce: `build/Release/photometric_benchmark.exe PATH_TO_IMAGE`.
The benchmark uses ten independent inspectors on the same real 780x588 image
with synthetic multiplicative lighting. It includes native comparison and heatmaps,
but excludes camera capture, HTTP, Java and PLC. Its workload differs from the
earlier MobileNet timing; compare only the paired off/on results in this report.

Smooth stains, low-contrast broad defects and actual illumination can be visually
ambiguous. Robust fitting and correction limits reduce unwanted adaptation but
cannot prove manufacturing-defect preservation. No labelled real-defect recall,
actual paired operator frame reproduction, camera/PLC deployment or 500ms
trigger-to-rejector certification was performed.
