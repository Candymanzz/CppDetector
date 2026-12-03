# Canonical geometric normal references — 2026-12-02

**2026-12-03:** tracked main lacked the integration described below; untracked
modules/tests remained. The complete path was restored and reverified, including
the live checkbox. [Current verification](geometric-restore-2026-12-03.md).

## Colour composition update — 2026-12-03

Geometric normal samples can coexist with the optional colour check. They modify
luminance only; a protected colour map is merged afterwards before native score.
Capture/store remain grayscale-learning scopes, not accepted colour variants.
[Contract and tests](color-geometric-2026-12-03.md).

## Task and decision

The owner reports that MobileNetV2 normal learning can leave a false alarm even
on the saved frame, while Adaptive ROI + local photometry performs well. They
requested additional references that follow ROI movement, rotation and distortion.
The particular reported neural failure has no pinned raw frame/settings here;
its cause is not diagnosed. A new deterministic pixel-comparison path is implemented
instead of changing neural acceptance thresholds or tile caps.

Scope: standalone `D:/Pj/CppDetector`, now `main / 371db6d` plus these working
changes. During the task the owner committed the previously staged experiments
(commit message `круто`); the agent did not commit, stage or reset them. Older
`420c606` experiment notes describe their original baseline. Main-app deployment,
physical I/O and positioning rules are unchanged; normal config is preserved.

Use the **already validated adaptive surface transform** for both primary and
alternate references. Capture a confirmed image in primary-reference coordinates;
each new frame is rectified into those same coordinates. This is equivalent to
moving the extra reference with the surface without repeatedly resampling the
stored sample. No additional per-defect alignment, free local flow, neural
features or new geometry estimator is introduced.

## Representation, preparation and comparison

`geometric_learning_enabled=false` by default. This mode requires Adaptive ROI
and is mutually exclusive with feature learning. The UI enables Adaptive ROI and
selects geometric learning explicitly. Disabling Adaptive ROI exits this mode;
its stored cases remain available when re-enabled.

For a version-pinned complete inspection, capture:

- The full raw BGR image rectified by that inspection's adaptive map.
- The raw source-footprint validity mask, before native interpolation/blur erosion.
- An explicit accepted-scope mask in reference coordinates. Automatic selection
  encloses the **canonical surface anomaly map**, with 10 original-pixel padding,
  intersected with source validity and native primary ROI/exclusions. The sample's
  prepared mask and current inspection's actual comparison mask are intersected
  again when applying it. Keeping the accepted domain native avoids a lossy
  work-mask upsample/downsample round trip at fractional-scale ROI boundaries.
  A manual API rectangle is interpreted in current-image coordinates and mapped
  through the exact pinned adaptive map.

The UI preview remains on the original inspected image, using `display_bbox`;
case rows show `scope_bbox` in primary-reference coordinates. Whole stored images
are needed to reproduce global/local photometric preparation, **not** to authorise
whole-image exclusion. Thumbnail endpoints crop to the accepted scope.

At save, startup and settings rebuild, prepare each active sample with the same
primary reference, native gray/resize/blur, validity-mask processing, global
brightness normalisation and optional local photometry as the current comparison.
Skip positioning and all learning while preparing an already registered sample.
Cache min/max comparison envelopes and checked masks only around its accepted
scope. This preserves preparation of the same saved frame exactly; the canonical
image remains raw and immutable. Cache work-size/region/kernel mismatches retain
the original comparison and report an error rather than using misplaced pixels.

During frame inspection, the existing learned-comparison hook receives the actual
post-photometry gray image. In each explicitly accepted, mutually visible region,
compare it against the cached alternate envelope; use the minimum of primary and
alternate pixel differences. The existing component filter, upper-corner logic,
score and heatmap then consume this adjusted diff. Original raw-before-learning
score and matched case IDs remain available. No anomalous-tile processing cap or
neural similarity veto can prevent applying a prepared saved sample.

Geometry/coverage failures and seam verdicts are not learned away. Legacy raw crops
and MobileNetV2 cases remain blocked in Adaptive ROI. Only this canonical mode sets
the typed geometry hook's learning permission. The optional empty hook retains
classic behaviour. Multiple alternate normal images can still combine pixelwise;
normal labels must be chosen by the operator, and unseen low-contrast or composite
defects require a labelled test set.

## Persistence and bounds

Separate lazy store: `config/<profile>_geometric_learning/learned-regions/`.
The existing service stores immutable full canonical PNG images and camera/primary
fingerprint metadata. Two hashed-source PNGs store source validity and accepted
scope. Masks are written before publishing case metadata; retries verify existing
mask contents. Incomplete writes can leave unused files, but missing image/mask
data disables a case instead of authorising an unobserved region. Old raw/neural
crops are not imported automatically.

Source identity includes primary, rectified pixels, validity and scope fingerprints;
same inspected source/scope saves idempotently. Stale versions, injected defects,
failed/incomplete geometry and empty unobserved selections are rejected. Camera,
mode and primary-reference changes cannot activate another domain's cases.
Deletion clears persisted case data and rebuilds the comparison cache.

At most 32 cases per camera and primary reference. At capacity a new save fails
explicitly; an idempotent retry still succeeds. No existing normal is silently
forgotten. Full images increase storage and memory, and preparation time grows
with the active sample count. Inactive historical cases are retained by the
underlying store; 32 is not a bound on total historical disk or RAM consumption.

## UI and verification

Enable **Геометрические допэталоны по адаптивному ROI**, inspect a known-good
false alarm, press **Дообучить**, then reinspect. Adaptive ROI + local lighting
compensation remain separate controls. New result fields:
`geometric_learning_enabled`, `geometric_learning_available`,
`learning_engine=geometric-reference-v1`. Diagnostics report per-case matched/
remaining pixels, preparation errors and `learning_ms`. The save response includes
preparation readiness and time. No samples are generated from unlabelled real
frames by the agent.

Release MSVC/OpenCV build and targeted C++/HTTP/UI tests passed. Controlled checks
cover same-frame acceptance (score 100 -> 0), repeated saves and pixel immutability,
translation/rotation/shear/quadratic surface distortion, a new defect inside the
learned scope after distortion, defects outside the scope, fractional scale and
exclusions, manual current-coordinate selection from a deformed capture, reuse
at the primary pose, fractional-scale ROI-edge repetition, camera/mode/primary scope, restart, deletion, invalid/injected
and stale frames, mode validation and the 32-case capacity/retry policy. Sharp
defects remain rejected on the controlled fixtures. Final regression after the
native-domain ROI-edge adjustment: **27/27 CTest passed** (67.56 s), all five HTTP
suites passed, and all eight JS suites passed. No production accuracy claim follows
from these controlled tests.

The isolated UI is running at `http://localhost:8081`, camera 0 reference
`f_0000603`, with Adaptive ROI, local photometry and geometric learning enabled.
Feature learning is disabled for this mode, with its stored cases retained.
Reference, sensitivity and existing tuning were preserved. Live smoke checks
confirmed the geometric engine, complete successful self-comparison and zero
geometric training cases; no real source photo was silently labelled as a normal
case. Report: `artifacts/geometric-live-smoke.json`. Refresh the browser to load
the new controls, then explicitly confirm a known-good false alarm in this mode.

CPU timing on Ryzen 5 5600GT (6 cores / 12 logical CPUs), single-thread OpenCV
inside each camera, 780x588 user photo with synthetic accepted variation:

| Workload | 1 sample/camera | 8 samples/camera |
|---|---:|---:|
| Single-camera alternate-comparison stage median / max | 0.104 / 0.124 ms | 0.707 / 0.752 ms |
| Same stage under ten-camera concurrent load median / max | 0.270 / 0.584 ms | 1.421 / 1.897 ms |
| Mean preparation per camera, outside inspection | 23.98 ms | 185.68 ms |
| Adaptive + photometry, no alternates: batch median / max | 131.57 / 138.01 ms | 129.82 / 147.55 ms |
| Same with alternates: batch median / max | 136.89 / 140.75 ms | 137.90 / 153.47 ms |

Twenty measured paired batches after two warmup pairs. Eight-case workload puts
seven different alternate patches ahead of the matching last sample; the first
sample removed one pixel and the final one removed the remaining 115. Median
full-batch overhead was 5.33 ms (one case) or 8.08 ms (eight), including the native
raw-score computation. It is not just the callback's 0.1/0.7ms time.

This repeats one image across ten inspectors. Timing includes existing adaptive
registration, local photometry, native comparison and heatmaps, but excludes
camera acquisition, HTTP/UI snapshot creation, Java, persistence/logging and PLC.
It does not certify the physical 500ms cycle. Preparation is outside this timing.
Reproduce: `build/Release/geometric_learning_benchmark.exe IMAGE [COUNT]`.
Reports: `artifacts/geometric-unit.log`, `geometric-benchmark-1.json`,
`geometric-benchmark-8.json`, `geometric-ctest.log`.

Open: exact reproduction of the owner's reported neural false alarm, labelled
manufacturing-defect recall, memory under many historical cases and full physical
cycle validation. The inherited adaptive model remains a bounded image-surface
approximation, not a calibrated 3D bucket model.
