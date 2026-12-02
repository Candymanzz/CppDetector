# Local feature-bank normal learning — 2026-12-02

Follow-up: [optional local photometric compensation](photometric-2026-12-02.md)
can now correct mild lighting before the main diff, independently of this model.
Feature extraction and stored raw aligned crops retain the representation below.

## Task, scope and decision

The owner reports that an accepted false alarm reappears in the same area with a
different shape. They explicitly requested a neural experiment in `D:/Pj/CppDetector`,
with a tight latency budget. This authorisation supersedes historical C2 (no ML)
only for this explicit standalone mode. Production deployment is not requested.

Use frozen ImageNet MobileNetV2 early/middle spatial features plus a local bank of
confirmed normal images, rather than a whole-image classifier or final pooled embedding.
MobileNetV2 is the initial CPU candidate; DINOv3 was considered as an alternative
feature extractor, but is not included in this implementation. Neither is assumed
to outperform the old matcher on unlabelled production defects.

The old native/robust modes remain available and default. Their sample directory,
normal crop format, thresholds, positioning and seam checks are preserved. A new
optional `LearnedComparison` callback runs before the existing component/score
calculation; an empty callback retains the imported numerical path. This is an
intentional standalone extension of `src/production/core/inspector.{h,cpp}`, not
an assertion of upstream byte identity.

## Representation and application

- 64x64 source-pixel tiles fixed in reference coordinates; 96x96 crops include
  context. Edge context is shifted inward; incomplete final tiles are not learned.
- Confirmed raw images are warped by the exact inspected `applied_shift` into
  reference coordinates before storing. Unsupported warp borders are excluded.
  The raw inspected image must remain unchanged, including on repeated saves.
- RGB / 255, local per-channel illumination removal (subtract Gaussian sigma 6,
  add 0.5), then ImageNet mean/std; pinned ONNX Model Zoo MobileNetV2-12, SHA-256
  `c0c3f76d93fa3fd6580652a45618618a220fced18babf65774ed169de0432ad5`.
  OpenCV DNN executes only through projection `Conv_20`; `Add_15` and `Conv_20`
  contribute stride-4/stride-8 features. The 96x96 source crop is resized to 64x64
  for inference; cell descriptors are sampled bilinearly in reference coordinates.
  The detail guard still uses native-resolution pixels. No final classifier is run.
- Each tile contains an 8x8 grid of 56-dimensional normalised descriptors.
  Compare the same cell against each retained normal example, with cosine distance.
  There is no global nearest-neighbour search across different cameras or positions.
- Also compare the native-resolution high-frequency residual (gray minus Gaussian
  sigma 2) against the **same** accepted example. A peak difference above the
  detail limit prevents suppression of that cell. This is a conservative guard,
  not a guarantee of detecting all folds, stains, blur or small printed defects.
- Only originally anomalous pixels inside confirmed tiles and the current ROI are
  suppressed. The original component filtering, upper-corner logic and score run
  afterwards. Raw versus adjusted score and matched source IDs remain available.
- Prepare/cache the bank on save, settings rebuild and startup; never build it in
  frame inspection. Each camera caches its own mutex-protected CPU network so
  cameras can run concurrently; there is no process-wide inference lock. Loading
  ten models costs additional memory. No Python service or runtime download.
- At most 256 tiles and the newest four examples per tile are retained in memory.
  At most eight anomalous tiles are processed per frame by default (configurable
  1–32); excess tiles keep the original diff. This is a work-count limit, not a
  guaranteed millisecond deadline. Broad false alarms can remain rejected.
- Missing model, invalid graph or preparation/inference error keeps the original
  comparison, reports `feature_error` and applies no classical learned fallback.
  Updates of diff are transactional so an inference exception cannot partially
  suppress a frame. Adaptive ROI still disables all sample learning.

## Settings, persistence and UI

Camera settings: `feature_learning_enabled=false`, `feature_learning_distance=0.12`
(0.001–0.5), `feature_learning_detail_limit=24` (1–64 gray levels),
`feature_learning_max_tiles=8` (integer 1–32). These are experimental engineering
defaults, not calibrated acceptance limits.

Settings are validated atomically with the existing camera update. The feature
store is opened lazily: classic mode creates no additional feature directories.
Samples use
the existing versioned learning API, but a separate
`config/<profile>_feature_learning/learned-regions/` store. Fingerprint, camera,
delete, restart and stale/injected-frame protections apply independently.
Changing mode selects its own list; it does not migrate old raw crops into the
aligned feature bank. The save response includes preparation readiness/timing.

UI: **Дополнительные образцы нормы → MobileNetV2: локальные признаки нормы**.
Enable, inspect a known-good false alarm, press **Дообучить**, repeat inspection.
Add other confirmed variations when necessary. The saved rectangle expands to
fixed tiles and context. Diagnostics show processing time, bank size, processed/
deferred tiles, accepted/detail-blocked cells, removed pixels and model errors.

Install: `powershell -ExecutionPolicy Bypass -File scripts/setup-feature-model.ps1`,
then the normal Release build. Model weights stay outside Git; their Apache-2.0
licence and verified-download instructions are in `models/`. `vcpkg.json` adds
OpenCV's `dnn` feature. `CPPDETECTOR_FEATURE_MODEL` overrides the model path.

## Verification and limits

Local Windows Release / MSVC 14.44 / OpenCV 4.14 DNN build passed. Model SHA-256
and JS syntax checked. New tests exercise changed smooth-shadow shape, retaining
a sharp defect in the same zone, independent detail guard, work-count cap,
unlearned-region preservation, model failure, deletion, idempotency, exact aligned
storage, camera/reference/mode isolation, settings validation, scale/exclusions,
restart and injected/stale-source guards. The confirmed synthetic sample's score
changed from 1.0 raw to 0.0 final. These are mechanics checks, not real defect labels.

The held-out smooth-shadow shape also changed from raw score 1.0 to final 0.0,
without saving that shape. A new sharp defect superimposed on this unseen shape
still rejects. The original feature-only prototype reduced the diff but still
rejected the changed shape; local illumination removal was added after the
end-to-end verdict check exposed that limitation. This explicitly introduces
invariance to smooth lighting, with the smooth-defect risk noted below.

Eight JS suites passed, including mocked feature controls and diagnostics.
Existing automatic-learning and learning-lifecycle HTTP suites passed on temporary
data. Final CTest verification passed **25/25** (65.00 s), including the held-out
shape verdict test. A dedicated feature HTTP suite also passed: unseen normal
shape accepted, a new defect on that shape rejected, mode/camera scope, retry,
stale version, restart and deletion restoring the raw rejection.
The first full run had 24/25 passes: the remaining test failed only because eager
feature-directory creation broke its fixed classic-mode cleanup. Lazy opening
removes that side effect without changing test assertions.

Measured on AMD Ryzen 5 5600GT (6 cores / 12 logical CPUs), single-thread OpenCV
inside each camera, CPU-only, no INT8 quantisation:

| Workload | Observed time |
|---|---|
| Synthetic changed-shadow feature stage, 6 tiles, 30 warm runs | median 21.16 ms; p95 22.44 ms |
| Synthetic feature-only 10-camera parallel batch, 10 runs | median 43.40 ms; max 45.76 ms |
| Prepare 9 synthetic normal tiles, including model load | 50.86 ms outside inspection |
| Real 780x588 user photo with synthetic lighting, 10 parallel native comparisons + heatmaps, 20 measured paired batches | classic median 102.57 ms / max 106.34 ms; feature median 178.75 ms / max 183.50 ms |

The last workload repeats the same source photo across ten independent inspectors;
it is not ten independently captured camera views. The feature stage used eight
tiles per camera; five further anomalous tiles were deferred. Median stage time
under concurrent load was 57.67 ms per camera. Batch median overhead was about
76.18 ms. Do not compare that number with one-camera latency or treat tile caps
as a time guarantee. Reports: `artifacts/feature-unit.log`,
`artifacts/feature-real-benchmark.json`, `artifacts/feature-ctest.log`.

The first 96x96-network prototype used a shared inference lock. The smaller input
and per-camera networks were selected after the initial cost proved excessive.
The second feature output was moved from the later `Add_32` to the earlier
32-channel `Conv_20` projection after repeating the shape/defect tests and timing.
This trades spatial feature resolution and memory for latency; native detail
checks remain. No benchmark from that abandoned configuration is a current claim.

Reproduce the real-image timing workload:
`build/Release/feature_learning_benchmark.exe PATH_TO_IMAGE`.
Launch an isolated UI with `scripts/run-feature-test.ps1 -Frames PATH_TO_ARCHIVE`.
It uses `artifacts/mobilenetv2-demo` for its own settings, references and samples.

For this session, the isolated server is available on `http://localhost:8081` with
`C:/Users/StykachevP/Desktop/iml-frame-archive2`, camera 0 reference `f_0000603`,
feature mode enabled and no real photographs pre-labelled as normal training cases.
The supplied photograph is only an initial comparison reference. HTTP smoke checks
confirmed the selected mode, zero samples, clean self-comparison and invalid-setting
rejection. The owner's pre-existing dirty `config/config_frames36_52aa31ea.json`
was not edited. Production files/services were not deployed or restarted.

No labelled production defect dataset has been supplied. Synthetic lighting and
painted defects can validate mechanics but cannot certify production accuracy.
Neither this feature nor its timing test certifies the 500ms trigger-to-rejector
deadline. Adding feature invariance may also accept a defect resembling normal
lighting; more permissive thresholds increase this risk. Positioning is unchanged.
