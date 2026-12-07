# 2026-12-07 — Main-app port inventory

Documentation-only31-item source audit. Existing surface/colour/seam ports
identified; remaining speed/partial-write/report/tuning work prioritized. Partial
label metadata, separate DNN/atlas and measured-scope limits recorded. No runtime
or profile changes. [Full matrix](D:/Pj/dd-v3-gitlub/defect-detector/knowledge/analis-surface/2026-12-07-cppdetector-port-inventory.md).

# 2026-12-04 — Inspection-based label defaults and camera1 tuning audit

Prefill Good/Bad with inspection provenance; preserve manual labels/regions and
avoid incomplete/injected/candidate truth. Seed coupled settings past plateaus;
show colour switch and precise small thresholds.36 CTest pass.128 camera1
trials still miss160; full99 has additional rejects/registration failures.
Conflicting settings not applied; live8081 updated with original profile.
[Details](camera1-tuning-prefill-2026-12-04.md).

# 2026-12-04 — Automatic tuning from operator labels

New20-frame review modal, good/bad + defect boxes, persistent annotations,
private background search, before/after metrics, conflicts, candidate-page preview
and guarded Apply.36 CTest pass. Real camera3 sandbox:90 OK/2 marked REJECT,
76.58ms; working reject10 unchanged. Server8081 updated. GUI visual check blocked;
mock-DOM/HTTP lifecycle passed. [Details](auto-tuning-2026-12-04.md).

# 2026-12-04 — Numeric autosave preserves untouched server settings

Replace full numeric-form writes with captured per-camera patches/queues; flush
before manual inspection, preserve/retry drafts and cancel debounce on reset.
Fresh app.js version;5 UI suites and targeted CTest pass. Restore camera3
tolerance5/color12 and validate reject10:90 normal OK,103/104 REJECT; live84ms.
Old/fast engines shared the17 pre-fix rejections under3/8; no C++ change needed.
[Details](parameter-autosave-2026-12-04.md).

# 2026-12-04 — Camera 3 latency reduced by about half

Exact inverse/SIMD maps, masked chroma cache and component/empty-visual shortcuts;
UI launcher defaults to4 OpenCV threads, CLI defaults to1 (explicit override).
Mean159.32→77.03ms over3×92 frames; scores/zones/metrics unchanged,32 CTest pass.
Server8081 updated. HTTP wall99ms;10-camera HTTP batch still3.2s. Painted103/104
retain zones but scores below21. Settings/normal bank/raw files preserved.
[Details, commands and verification](camera3-performance-2026-12-04.md).

# 2026-12-04 — Camera 3 normal-series calibration

Camera3 only: colour8→12, tolerance3→5, two scoped geometric normals; sensitivity
.85/reject21 retained. All92 normal frames now OK (22 false rejects before), live
and reloaded profile verified. Injected defects92/92 reject;44/48 local probes
detected, weak boundary changes remain a measured limitation.
[Dataset, decision, checks and artifacts](camera3-false-rejects-2026-12-04.md).

# 2026-12-03 — Joint colour check and geometric normal samples

Removed their mutual switch exclusion, separated luminance learning from protected
colour and restored joint training eligibility. Native scoring/core unchanged.
Added joint HTTP lifecycle/defect test and masked-map regression; real H/cross/clean
comparisons retain colour-only results. 30/30 CTest passed; localhost:8081 updated,
both flags enabled on camera6 with other user parameters retained.
[Details](color-geometric-2026-12-03.md).

# 2026-12-03 — Colour evidence and wider false-positive verification

Added independent colour checkbox/threshold, Lab a/b cache, same-geometry masked
comparison, native scoring, diagnostics and learning isolation. Replaced fragile
camera6 high-sensitivity tuning. Original H/current cross detected; shown edge
frame clears. 69 archive images OK without zones;4 registration failures remain.
29 CTest passed; timing/colour/accuracy limits recorded.
[Details](color-comparison-2026-12-03.md).

# 2026-12-03 — Camera6 grey-letter detection settings

Authorised live tuning only: sensitivity0.96, comparison tolerance1px, area20,
threshold45; paired/budget off. Marked frame rejects62.571, exact unmarked archive
pair accepts0, twelve additional archive images accept. Other cameras unchanged.
No algorithm changes; only a portion of the stroke is detected in grayscale.
[Evidence, rollback and limits](letter-h-tuning-2026-12-03.md).

# 2026-12-03 — Optional coherent comparison, budget and independent pose

Five separate default-off checkboxes, per-camera persistence and diagnostics.
Paired comparison retains an unpaired cut hidden by native envelope; budget
overflow returns strict cells and incomplete control. Manufacturing pose limits
can reject while retaining compensation. Old native/neural/geometric modes remain
available; paired temporarily bypasses samples. 29 CTest, seven legacy HTTP and
eight JS suites passed. User config/invalid contours preserved.
[Implementation, tests, timings and limits](comparison-2026-12-03.md).

# 2026-12-03 — Feature audit; existing ROI mismatch identified

No additional disconnected yesterday's feature found. Seven HTTP/eight JS suites
pass; real-profile migration fails because ROI exceeds reference size on cameras
0/2/3/4/5/8/9. Confirmed present before geometric restoration. Profile retained,
contours not auto-rescaled. [Evidence](feature-audit-2026-12-03.md).

# 2026-12-03 — Restore canonical geometric normal references

Connected remaining modules to CMake, App, Inspector and web; restored pinned
capture/scope, persistence, post-photometry comparison and mode/eligibility guards.
27 CTest, geometric HTTP and three JS suites passed. localhost:8081 serves the
checkbox again; user config preserved. [Details](geometric-restore-2026-12-03.md).

# 2026-12-02 — Optional local lighting compensation

Added bounded, robust local gain/bias correction before native difference,
per-camera settings, per-result diagnostics, persistence/HTTP tests and CPU
benchmark. No normal samples are needed. [Checks and limits](photometric-2026-12-02.md).

# 2026-12-02 — Optional MobileNetV2 normal learning experiment

Added fixed local features, separate persistent normal bank, detail guard, bounded
inference, per-camera controls/diagnostics and pinned model download. Classic path
remains selectable. [Decision, checks and limitations](feature-learning-2026-12-02.md).

# Consistent seam plots and setting snapshots — 2026-11-24

Removed the extra aggregate line, added separate width/side plots and short-event
colors, plus used settings and stale-result guidance. Detection results on 20
photo comparisons remain identical; 23 CTest, eight JS and Chrome/HTTP pass.
[Diagnosis, behavior and evidence](seam-plot-2026-11-24.md).

# Paired mask inspection — 2026-11-24

Independent two-side paths, width/local disappearance limits and cross-section
visuals replace OR acceptance in mask ridge. 23 CTest, eight JS suites and nine
Chrome/HTTP groups pass. Stricter original-photo outcomes require calibration.
[Method, evidence and limitations](seam-pair-2026-11-24.md).

# Reference seam and one uniform tolerance — 2026-11-24

Added explicit reference capture, immutable model/signature, one common allowance,
reference-relative matching and preview/overlay bounds. A late capture remains
camera-scoped; reference/point changes invalidate confirmation. Release, 23 CTest,
eight JS suites and ten real-browser/HTTP groups pass; f92 remains incomplete.
[Reasoning and evidence](seam-reference-2026-11-24.md).

# Connected seam mask and real preview — 2026-11-24

Added per-camera opt-in mask/path search, two edge thresholds, coverage/gap
guards and a versioned source/mask PNG preview. Camera-6 f80 coverage improves
29.98%→100%; four unlabelled exceedances remain in the 16-frame snapshot.
Release, 22 CTest, eight JS suites and nine HTTP/Chrome groups passed.
[Implementation, validation and limits](seam-mask-2026-11-24.md).

# Fixed complete image and compact inspection result — 2026-11-24

Removed left-column scrolling, fitted the complete image to its viewport, pinned
the verdict below it and moved every tool/detail/graph into the right menu. Four
existing UI suites and real-photo Chrome/HTTP wheel/ROI/layout checks passed.
[Follow-up behavior and reasoning](sidebar-seam-2026-11-24.md#follow-up-keep-the-whole-bucket-and-verdict-visible).

# Camera menu scroll and seam plot — 2026-11-24

Bounded independent settings scrolling, restored native seam overlay diagnostics
and new readable tolerance/deviation plot with missing/excluded states. Release,
21 C++ tests, eight JS suites and real-browser/HTTP checks passed; checked old/new
inspection results match. [Details and limitations](sidebar-seam-2026-11-24.md).

# Local file input for unwrap inspection — 2026-11-19

Added camera upload/remove controls above inspection and beside original images,
explicit local mode, shared decoding and preview/inspection, clear failure states,
stale-decode guards and file metadata reports. Sixteen Chrome scenarios, three
layouts, syntax and four existing UI suites pass; no API writes occur.
[Behaviour and limitations](local-uploads-2026-11-19.md).

# Atlas false-rejection correction — 2026-11-19

Added pre-warp source motion/photometry, native ROI/exclusions and explicit profile
comparison tolerances, working-area coverage, consistent previews/coordinates,
fine manual seam controls and v2 reports. Positions 2–4: REJECT → OK without
raising the rejection threshold. Existing/new unit tests and 16 Chrome scenarios
pass; full geometric stitching remains open.
[Details](atlas-quality-2026-11-19.md).

# 2026-11-19 — Clear seams with partial reference alignment

Removed transparent overlap ghosting; added reference-only feature fitting,
signature reuse, reset and explicit partial-fit status. Corrected ownership/source
mapping for 2D transforms. Front views 0/3 improve; full calibration is not
established. Old/new tests and 13 Chrome cases pass. [Results and limitations](reference-stitching-2026-11-19.md).

# 2026-11-19 — Visible per-camera input selection

Added a top **Кадры для инспекции** block with file lists, ordinal/count,
previous/next, an explicit summary and reference-mode labels. Preview selections
stay synchronised; stale inputs/results are invalidated. Existing UI and nine
actual-HTTP Chrome interactions pass. [Details](frame-selection-2026-11-19.md).

# 2026-11-19 — Experimental inspection through the developed surface

Added fixed-ownership inspection atlases, global registration, bounded brightness
correction, circular connected regions, explicit complete/incomplete bucket verdicts,
parameter controls, aligned/reference views and a JSON report. Controlled defects,
missing inputs and existing UI behavior pass checks. Real-photo differences still
need calibration and review. [Results and limitations](surface-atlas-inspection-2026-11-19.md).

# 2026-11-19 — Bucket surface unwrap tab

Added separate bucket panoramas, editable curved boundaries/cylinder projection,
raw/rectified previews, source coordinates, reference differences, coverage and
PNG/JSON exchange. No native verdict/configuration changes. Core, existing UI and
actual-HTTP Chrome checks pass. [Details and limitations](surface-unwrap-2026-11-19.md).

# 2026-11-16 — Camera inspection counts and keyboard actions

Moved both camera inspection buttons into the sticky header, added last-run
defective-frame/incomplete/error counts and Ctrl+Enter / Ctrl+Shift+Enter actions.
Batch snapshots are per-camera; pending and late-response guards protect results.
Syntax, four mock-DOM suites and Chrome at three viewport sizes pass.
[Details and limits](inspection-header-2026-11-16.md).

# 2026-11-16 — Record the combined implementation in Git

At the owner's follow-up request, record the validated adaptive/core integration,
tests, documentation and preserved local data in one commit. Code matches the
successful Release/20 CTest and HTTP/UI verification; no algorithm change is added
while committing. [Preservation and checks](git-pull-2026-11-16.md).

# 2026-11-16 — Pull main and preserve adaptive ROI

Pulled bf74c6b -> b0535b0 and resolved ten conflicts after restoring local edits.
Kept incoming core/label tracking/shared tolerance UI with local adaptive geometry,
profiles and five learned cases. Release, 20 CTest, five HTTP/migration scenarios
and three mock-DOM UI suites pass. Changes remain uncommitted; see [resolution, preservation and checks](git-pull-2026-11-16.md).

# 2026-11-09 — Optional adaptive ROI

Added bounded feature-based reference-surface mapping, actual coverage masks,
current-frame overlays, per-camera settings and NOT_INSPECTED status. Disabled
learning in this experimental mode; saved data remain compatible. Added geometry,
mask immutability, cylindrical-fixture, seam, persistence, HTTP and UI checks.
[Behavior, reasons and verification limits](adaptive-roi-2026-11-09.md).

# Inspection exclusions — 2026-11-06

Draw polygon zones in the camera setup to skip inspection inside them. Exclusions
are persistent per-camera holes in ROI and also apply to the seam.
[Behavior, reasons, checks and limits](exclusion-zones-2026-11-06.md).

# 2026-11-04 — Fixed normal-region masks at shifted ROI boundaries

Shared native matcher correction; actual learned camera-1 source frame score
70.729% -> 0%, threshold remains 60%. Existing sample reused, new defect still rejects.
Added learned_placement_test. [Full report](learned-placement-fix-2026-11-04.md).

# 2026-11-04 — One-click automatic normal regions

Replaced manual selection with «Дообучить»: bounds from all nonzero raw heatmap
pixels plus 10 source px, versioned original-image preview, visible green rectangle,
automatic save. Empty/injected/stale inspections are guarded. Native code/data unchanged.
[Details and validation](automatic-learning-2026-11-04.md).

# 2026-11-04 — Production snapshot 20909141

Imported current core/service, replaced the local learning hook with native robust
learning, added metric tolerances/calibration and corner diagnostics, scale step 1%,
production sensitivity-zero seam handling, and current regression tests. Data paths
are retained. [Scope, validation and limitations](production-sync-2026-11-04.md).

- 2026-11-02: local moving-shadow learning experiment: independent search radius, moved change mask,
  bounded smooth illumination compensation, native-mode fallback, per-case UI/JSON diagnostics and regression
  tests. See [local-learning-v2.md](local-learning-v2.md). Main application code unchanged.

- 2026-11-02: ported full native detector/service 52aa31ea: region normal examples, persistence and deletion,
  sensitivity-dependent score/endpoints, connected components, independent alignment limits; added Russian UI
  region selection/case previews, isolated profiles and regression/HTTP checks. See [learning-port.md](learning-port.md).

# Changelog

- 2026-10-26: ported the reference-cache correction from defect-detector-v3 cpp-detector (bfd9b54a): clone the alignment thumbnail before phaseCorrelate so its in-place Hann window cannot mutate shared reference data. Added repeated/concurrent warm/cold cache regressions and changed square-ROI adapter parity from cache diagnostics to immutable-cache/stable-result assertions.

- 2026-10-26: superseded the X/Y-only port with a full local mirror of position-x-y core 885a79ed. Native score, ROI-thumbnail alignment/confidence, original-pixel settings, min-area scaling, seam and heatmap now run behind the existing UI; edge no longer affects verdicts. Added separate native profiles/logs, preserved old scenes/configs, native defaults button and parity tests.

- 2026-10-26: ported the independent X/Y shift tolerance from defect-detector-v3 position-x-y (885a79ed): per-axis alignment limits and rectangular comparison envelope, two web sliders, backward-compatible legacy config loading, per-axis result/log diagnostics and CTest coverage. CppDetector's existing score/downscale/geometry behavior is preserved.

- 2026-10-20: PLAN.md written; skeleton (CMakeLists, vcpkg.json, CMakePresets.json, src/main.cpp); KB created; vcpkg cloned to D:\vcpkg.
- 2026-10-20: vcpkg deps built (OpenCV 4.14.0, httplib 0.62, nlohmann 3.12). Added src/inspect/inspector.{h,cpp} and a console runner in src/main.cpp (args: root sens thr [defect]).
- 2026-10-20: web test UI (grid of 10 cameras, per-camera setup with ROI polygon editor, auto-ROI, reference pick/upload, manual/uploaded/all-frames inspection, decision log view), JSON API, JSONL decision log + reject overlays, config persistence, emulated stream. Measured: batch 250-310 ms wall for 10 cameras incl. overlay and logging.
- 2026-10-20: test-pr-ph support (API: /api/testfiles, /api/reference_testfile, /api/inspect_testfile; UI controls); size_mismatch guard in Inspector. Camera 0 currently configured with good1 as reference (config/config.json, config/ref_cam0.png).
- 2026-10-20: added `--bench` console benchmark (src/app/bench.cpp); results in decisions.md D9.
- 2026-10-20: default dataset = frame/frames36; settings per dataset (config_<name>.json); --bench accepts --frames and --dataset-only; bench runs downscale 1.0/0.7/0.5.
- 2026-10-20: reviewed defect-detector-v3 (branch core-dev-p) for integration; created integration-in-main-application.md; no integration code yet.
- 2026-10-20: integration implemented in defect-detector-v3 (cppAnalisSurface service, Java CppAnalisSurfaceHttpSupervisor + DetectorBackend + settings proxy, front-end DetectorSettingsPanel, config examples, README). See integration-in-main-application.md. CppDetector also got: per-dataset config files, default dataset frames36, size_mismatch guard, --bench.
- 2026-10-20: cppAnalisSurface got rebuild-and-run / run scripts with dependency auto-install (integration doc 5.3a).
- 2026-10-20: main app root launch scripts adapted for the cpp detector (no Python needed with backend: cpp).
- 2026-10-20: python_parallelism corrected to 10 (was 1 and serialised the cameras), see D16.
- 2026-10-21: cppAnalisSurface file logging (logs/, JSONL per inspection + event log + minute summaries), see D17.
- 2026-10-21: seam geometry check added (D18): seam.{h,cpp}, per-camera `seam` settings/API/UI card, overlay (cyan band, green centre, red bad points), reason `seam_deviation`; camera 4 of frames36 preconfigured.
- 2026-10-21: rebuild-and-run.{ps1,cmd} / run.{ps1,cmd} + scripts/common.ps1 (copied from cppAnalisSurface): auto-install VS Build Tools, CMake, git, vcpkg, libraries; run opens the UI on frames36.
- 2026-10-22: seam check generalised to a polyline (D19): control points + Catmull-Rom axis, modes ridge (seam) / step (label edge), polarity, local reference fit, skip segments, max_gap; "Взять из точек ROI" in the UI; legacy p0/p1 configs still load.
- 2026-10-22: geometry check split into two independent zones per camera, "Стык" (seam) and "Кромка" (edge); old step-mode seam config migrates to edge; per-zone deviation graph in the overlay and per-zone debug sets in logs/seam.

- 2026-11-13: imported production inspection/positioning from defect-detector-v3/boobs+pasha eefefce4 via an adapter; added 0..30 mm controls, production sensitivity and original-pixel diagnostics. Release build, 5 tests and 288 parity cases passed. See [report](production-inspection-port.md).

- 2026-11-13: resolved merge ed170af/bf74c6b with one eefefce4 core, incoming learning/exclusions, consistent UI identity and 30mm controls. Release, 18 CTest targets and HTTP/UI checks passed. [Report](merge-core-2026-11-13.md).

- 2026-11-13: optional confirmed label contour, displacement/boundary verification, visible-overlap comparison mask and fail-closed diagnostics. Release + 19 CTest targets + mock UI passed. [Details](label-tracking-2026-11-13.md).
- 2026-11-13: Added per-camera label tracking checkbox. Disabling preserves the
  confirmed contour and restores ordinary ROI inspection; state persists on restart.
- 2026-11-13: Removed the extra label perimeter guard at user request. Comparison
  tolerance no longer reduces the inspection mask; shift-dependent overlap remains.
- 2026-11-13: Matched boobs+pasha comparison UI with one shared 0..15 px relaxation
  slider; made label boundary-color support diagnostic instead of early rejection.
- 2026-11-13: Added fixed 2 original-pixel per-axis label guard, scaled for analysis
  resolution, independent of comparison relaxation.
- 2026-11-13: Reduced fixed label inset from 2 to 1 native pixel per axis; nearest
  analysis-pixel rounding retained (zero inset at 50%). Label regression passed.
