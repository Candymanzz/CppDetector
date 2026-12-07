# 2026-12-07 — Audit actual main-app integration before choosing further ports

**Request:** inventory all new/changed functions, accounting for previous ports.
**Decision:** compare current code/CMake/UI in main test-15/85a38c2d against this
main/07b0bae +dirty tree, record31 items in main KB. Prioritize partial settings
writes, exact performance improvements, diagnostics, then offline tuning. Already
integrated surface/colour/seam stay in place; partial label metadata is not a full
native port, DNN/atlas remain experiments. Whole-tree replacement would duplicate
features and overwrite newer main pipeline contracts. **Checks:** source/doc audit
only; no builds/tests/timing/runtime revalidation. Historic04.12 numbers dated.
**Outcome:** documentation updated, no algorithm/config/runtime changes or commits.
[Inventory, code evidence and limits](D:/Pj/dd-v3-gitlub/defect-detector/knowledge/analis-surface/2026-12-07-cppdetector-port-inventory.md).

# 2026-12-04 — Prefill inspection labels and explore coupled tuning settings

**Request:** independently tune camera1 painted159/160 and prefill Good/Bad from
existing inspections. **Finding:**19 trials exhausted a plateau, both bad had0
accepted pixels. **Decision:** persist source-tagged baseline defaults, preserve
manual labels/regions, reject incomplete/injected/candidate truth; seed coupled
settings without waiting for improvement, include finer area/tolerance and colour
activation when compatible. Keep explicit feasible-only Apply. **Why:** operator
corrects existing predictions; isolated one-parameter moves can all miss a faint
small defect. A more expensive full grid was not implemented. **Checks:**36 CTest,
additional UI/API regressions, manual grids including paired/colour/geometric
alternatives in sandbox;128 original-mode trials give0 false/1 missed160 on20,
71.05ms. Full99: original6 false +8 incomplete; candidate5 +8 and still misses160.
**Outcome:** no suitable settings found, no candidate applied; live profile and
operator boxes preserved; updated EXE on8081. Scope/mean timing is explicit;
normal-bank experiments stayed in sandbox. GUI/Linux/hardware not validated.
[Implementation, results and artifacts](camera1-tuning-prefill-2026-12-04.md).

# 2026-12-04 — Add operator-labelled automatic parameter tuning

**Request:** pages of about20 frames, good/bad labels and defect regions, search
the five inspection controls, show errors/time/conflicting frames, explicit Apply.
**Decision:** bounded search through a private Inspector with frozen reference,
ROI/learning/images; cheap threshold selection from actual scores, followed by
a real final inspection. Every marked box needs3 accepted anomaly pixels and
the frame must reject. Persist reference-scoped annotation sidecars; require a
version/hash-valid ready job for Apply. Keep all operator labels instead of a
holdout split, per the requested review/correction flow. **Why:** reuse actual
detector behavior and avoid changing working settings or learning during search;
area evidence avoids accepting an unrelated alarm. A full grid would spend many
unnecessary inspections; the bounded neighbor search is the first prototype,
with explicit limited-search conflict wording. **Checks:**36/36 CTest plus
startup/header/autosave UI; extra native search scenario passes. On92 real
camera3 frames in sandbox, reject25→10.23679 removes2 misses, gives0 false/0
missed/0 incomplete with region evidence48/44 pixels,76.58ms; normal live-path
batch after sandbox Apply gives90 OK/2 REJECT,77.27ms. **Outcome:** EXE on8081
updated; production profile reject10 and empty annotations preserved bytewise.
**Open:** visual GUI inspection blocked by tool ACL/automatic browser approval;
mock-DOM and HTTP passed. No Linux/hardware/new-series checks or production port.
[Workflow, architecture, artifacts and bounds](auto-tuning-2026-12-04.md).

# 2026-12-04 — Prevent stale numeric autosave from replacing camera tuning

**Problem:** user reports false rejects after speed work; live tolerance/color
returned5/12→3/8. Old/fast engines both give17 rejects (16 false) on the current
profile. **Decision:** save edited numeric fields only, capture camera/debounce,
serialize saves and flush before inspection; discard pending drafts on reset.
Restore5/12, then select reject10 after an isolated check accepts90 normals and
rejects both painted103/104. Initially retaining25 would miss both paintings.
**Why:** whole-form autosave demonstrably overwrites unseen server changes;
partial patches fix that mechanism without slowing/changing C++ detection.
**Checks:**5 UI suites plus targeted CTest1/1, full92-frame old/fast A/B and final
CLI/live runs;90 OK/2 marked REJECT, no incomplete control. Live mean84.27ms,
CLI76.90ms; other profile fields/cameras preserved. **Limits:** no HTTP-author
audit to prove which client performed the historical reset; no interactive
browser/new-series validation. Margin7.212→10 is limited. Refresh open tabs.
[Evidence, implementation and artifacts](parameter-autosave-2026-12-04.md).

# 2026-12-04 — Reduce camera-3 latency while preserving inspection evidence

**Request:** roughly80ms instead of160; retain the newly painted f103/f104.
**Decision:** exact quadratic inverse with double SIMD/scalar fallback, immutable
chroma envelopes with exact dynamic-mask boundaries/fallback, cropped component
work and zero-heatmap shortcut. UI launcher selects4 OpenCV threads; direct CLI
keeps1 with an explicit bounded override and records threads in reports.
**Why:** profiling found geometry69ms/comparison62ms. Exact computation/cache
changes preserve evidence without changing scale or inspection settings;1/2/4
thread tests support4 for UI latency. Split-channel morphology was slower and
removed. **Checks:**32 CTest,276 full-frame A/B results (including non-timing
metrics) identical,48 probes identical (44 reject),92 injections reject,
20 samples across10 cameras unchanged. Mean159.32→77.03ms,p95 80.4; HTTP wall99.
Live8081 updated with the validated EXE, original profile/raw hashes retained.
**Limits:** f103/f104 scores14.436/13.261 remain below reject21;4 weak probes
still pass. Full10-camera HTTP batch remains about3.2s;500ms machine deadline
not achieved or certified. No Linux/hardware/new-series validation, no push.
[Evidence, implementation and rollback](camera3-performance-2026-12-04.md).

# 2026-12-04 — Tune camera 3 using the owner's all-normal dataset

**Request:** minimise false rejections; the owner labels every current camera-3
test image normal. **Decision:** retain sensitivity .85 / reject21, set comparison
tolerance5 and colour12, capture two pinned geometric normals from f161/f169.
**Why:** residual luminance/colour edges reject22/92; disabling colour alone
does not solve them. Sensitivity.75 without samples accepts all but detects fewer
local synthetic probes; colour11 leaves less normal-score margin than12.
No ROI trimming, primary-reference replacement or rejection-threshold increase.
**Checks:** fresh CLI and live API92/92 OK, self-reference0, injected92/92 REJECT,
44/48 local probes detected, exact other-camera config equality and matching
sample source fingerprints after applying to live profile. **Tradeoff:** four
weak12×12 boundary patches pass; no real-defect recall or new-series validation.
Code unchanged; full CTest/hardware timing not run. Profiles and two samples
persisted, backup/JSONL evidence retained; no commit/push.
[Full evidence and rollback](camera3-false-rejects-2026-12-04.md).

# 2026-12-03 — Combine colour evidence with geometric luminance learning

**Request:** jointly enable colour checking and adaptive geometric normal samples.
**Decision:** retain separate luminance/color maps; run existing geometric learning
only on luminance, then max with protected color before native scoring. Relax only
the corresponding mode/API/UI guards. **Why:** removing the switch exclusion alone
would let a grayscale alternate erase equal-luminance colour defects. **Checks:**
joint HTTP learns a brightness variant but retains new colour in its accepted
scope, including after an accidental colour-sample save; restart/modes/UI pass.
Real current-profile scores/zones match colour-only for H/cross/two clean frames.
Masked-map leakage discovered by that real check was fixed before installation and
covered by a unit test. **Tradeoff:** colour variation still cannot be learned by
grayscale samples; diagnostics maps remain pre-learning; bank costs still apply.
[Contract, evidence and limits](color-geometric-2026-12-03.md).

# 2026-12-03 — Replace fragile grey-letter tuning with opt-in colour evidence

**Problem:** the previous13-image tuning overfit weak grey contrast and produced
false right-edge zones on f_0000411. Full73-image checks exposed the limitation.
**Decision:** separate default-off Lab a/b comparison with masked tolerance and
threshold, preserved through local relaxation, native component scoring and
learning isolation. On camera6 use sensitivity0.60/tolerance3/threshold22 and
colour8; preserve ROI/exclusions and geometry limits. **Why:** increasing global
sensitivity amplifies edge/print residuals; restoring photo alone leaves failures.
Colour preserves the signal of grey-on-yellow at a quieter grayscale setting,
without cutting away inspected borders. **Checks:** original H score100, current
replacement cross53.488; f411/clean pair0;69 archive OK without zones,4 explicit
failed registrations. 29 CTest passed plus targeted final5,6 legacy HTTP and4 UI.
**Tradeoffs:** lower grayscale sensitivity changes subtle achromatic detection;
Lab lighting ambiguity/min-size/envelope limits remain. Ten-camera all-colour
batch median210.53ms; no universal200ms deadline claim.
[Evidence, exact settings and limits](color-comparison-2026-12-03.md).

# 2026-12-03 — Tune the grey letter using an actual marked/unmarked image pair

**Request:** detect the owner's drawn grey letter H; settings changes explicitly
authorised. **Finding:** colour change has weak grayscale contrast; existing
sensitivity0.8/component thresholds miss it even when paired retains strict diff.
**Decision:** camera6 sensitivity0.96, classic envelope1px, min area20, rejection45;
paired/budget off, adaptive/photo/ROI guard retained. **Why:** increasing paired
sensitivity produces excessive text zones on the original too. Classic1px gives
marked62.571 versus clean0 and <=36.598 on12 additional archive images, so45
separates this limited sample. **Verification:** isolated HTTP sweep, then live
marked REJECT/clean OK; other camera API fields unchanged; overlay reviewed.
**Tradeoff:** only part of the grey stroke is flagged; equal-luminance colour
defects remain unsupported. No colour algorithm added, production accuracy not
established. [Exact settings, backup and evidence](letter-h-tuning-2026-12-03.md).

# 2026-12-03 — Isolate a conservative comparison experiment behind checkboxes

**Problem:** native local min/max can reuse a white reference strip to hide newly
added cut pixels; positioning and physical tolerances were coupled. **Decision:**
five independent default-off flags for ROI-safe envelope, coherent paired local
translation, per-cell suppression budget, maps and separate pose rejection.
Paired uses one validated translated reference per cell, preserving strict diff
when evidence fails, and bypasses normal samples for an isolated experiment.
**Why:** a global percentage alone could hide a small cut, and removing border
bands would remove inspection coverage. Coherent evidence plus a local budget
addresses those mechanisms without adding neural inference. Exact pixel transport
was not implemented: offset/balance validation is cheaper and conservative, but
not a global colour-count conservation guarantee. Weak/single-edge/subpixel cases
may remain false alarms. **Checks:** 29 CTest, seven legacy HTTP and eight JS suites
passed; comparison HTTP checks budget/incomplete verdict, maps/versioning and pose.
Real-image/synthetic-warp benchmark: single new stage median9.45ms; ten-inspector
batch median157.28->177.28ms, max182.14ms, excluding acquisition/PLC/PNG. No machine
deadline or labelled accuracy claim. Existing invalid ROIs/config preserved.
[Details, alternatives and open limits](comparison-2026-12-03.md).

# 2026-12-03 — Audit remaining features without altering inspection contours

**Request:** check whether more yesterday's work is disconnected. **Findings:**
adaptive/local photometry/neural/canonical/native learning and masks are wired;
seven HTTP and eight JS suites pass. Real-profile migration fails on a sensitivity
PATCH because inherited ROI exceeds current reference dimensions in seven cameras.
Same contours/dimensions appear in the pre-restore snapshot. **Decision:** retain
the user's profile, document this as an open data/validation issue, and avoid
guessing a new ROI scale or silently changing inspected coverage. No source or
runtime-settings changes during the audit. **Next verification:** reconcile ROI
with the intended references and rerun the real-profile test.
[Evidence and limits](feature-audit-2026-12-03.md).

# 2026-12-03 — Restore missing geometric learning integration

**Problem:** main/371db6d retains untracked geometric modules/tests but no build,
application or UI wiring. **Decision:** restore the complete canonical-sample path,
not just its checkbox; use actual post-photometry pixels and pinned scope/validity,
keep native/neural stores separate. **Checks:** Release; 27 CTest; geometric HTTP;
three mock-DOM suites; live localhost HTML/API; byte-identical user config.
Same frames36 dataset, no production deployment or new performance claim.
[Details](geometric-restore-2026-12-03.md).

# 2026-12-02 — Compensate mild local lighting before native comparison

**Problem:** visible print under a mild local shadow is darker than its reference.
**Decision:** optional bounded local affine photometry, fitted robustly on a
masked thumbnail, before the existing diff/score stage. No additional training.
**Why:** preserve the native detector and make lighting correction spatially local
at low CPU cost. The first Gaussian-moment fit was slow (~52 ms on the synthetic
fixture) and too diffuse; sliding box moments plus final field smoothing solved
that fixture at about 6 ms. **Tradeoffs:** smooth stains may resemble illumination;
strict limits can leave false alarms. **Checks:** Release, targeted shadow/
brightening/defect/mask/cap/pose/persistence tests and four HTTP suites passed;
final **26/26 CTest** and eight JS suites also passed. CPU compensation stage
median 10.79 ms on one 780x588 image; median 10-inspector batch overhead 25.98 ms
(165.96 -> 191.94 ms), excluding acquisition/PLC. Existing
photometric-off behaviour and owner tuning remain available. **Documentation
correction:** the older architecture summary said process-wide feature network;
actual MobileNet code uses per-camera networks, and that stale line is corrected.
[Implementation, results and limits](photometric-2026-12-02.md).

# 2026-12-02 — Test fixed local normal features instead of exact anomaly shape

**Problem:** false alarms recur with a different shape in an already confirmed area.
**Decision:** explicitly selectable frozen MobileNetV2 spatial features, bounded
camera/reference-local normal bank, and a same-example high-frequency detail guard.
Preserve original scoring with an optional callback and keep sample stores separate.
**Why:** generalise local appearance without making the whole zone an exclusion;
avoid full-image neural processing and online weight training. DINOv3 is deferred
as an alternative extractor because CPU cost must first be measured. **Tradeoffs:**
bank/tile caps can leave false alarms; learned invariance can hide similar defects;
detail guard can reject valid lighting variations. Local illumination removal
was added after a held-out shape initially reduced the diff without changing the
verdict. The first 32-channel projection replaces the later residual output to
reduce cost. **Verification:** Release, 25/25 CTest, eight JS suites and three HTTP
suites passed. Held-out normal shape accepts; a superimposed sharp defect rejects.
Measured 10-inspector real-image/synthetic-lighting batch median 178.75 ms versus
102.57 ms classic, excluding acquisition/PLC. Production accuracy remains unverified.
[Implementation and results](feature-learning-2026-12-02.md).

# Explain width events and retained results — 2026-11-24

The owner saw local marks but a quiet deviation plot. Separate width and both
edge signals, remove the aggregate source line that could switch boundaries,
qualify short events visually and report used settings with stale-draft feedback.
Why: width is not geometric dev, and slider edits do not reprocess an old image.
Tradeoff: denser diagnostic, while numerical decisions and owner tuning remain
unchanged. Release, 23 CTest, eight JS suites and six Chrome/HTTP groups pass.
Twenty photo contracts match; isolated f95 changes from OK to width REJECT
only when the configured length changes from 29 to 6, at the same measurements.
[Diagnosis, behavior and evidence](seam-plot-2026-11-24.md).

# Check both mask boundaries and width — 2026-11-24

The owner demonstrated one-sided paint accepted through the opposite boundary and
requested mask/path development. Require an automatic primary-reference pair, two
polarity paths and local side-loss/width checks. Simple AND alone cannot prevent
dropping the second track or replacing it with a narrowed-stripe edge. No reference
capture step is added to mask. Tradeoffs are stricter visibility, per-inspection
preparation and a need for labelled calibration. Release, 23 CTest, eight JS suites
and nine Chrome/HTTP groups pass; both injected real-reference uploads reject.
Six native comparisons retain numbers; 16 unlabelled originals give 2 OK, 8 REJECT
and 6 incomplete results. Keep the owner's band 5 and 3.8/5.4 tolerances. [Method, evidence and limitations](seam-pair-2026-11-24.md).

# Capture the reference seam and expose one tolerance — 2026-11-24

Context: the owner identified a nearby black square behind a path jump and asked
to learn the seam on the reference, then widen a single uniform allowance.
Decision: explicitly confirm one stable reference boundary, persist its identity
signature, match it using appearance/polarity and existing pose compensation, and
measure current deviations against the frozen shape. Why: current-image fitting
can adopt a neighboring printed edge and redefine the baseline. A larger numeric
limit alone would keep the identity problem. Previous methods remain in a closed
compatibility section. Tradeoffs: one selected boundary, confirmation after
reference/point changes and explicit incomplete control when support is lost.
Release, 23 CTest, eight JS suites and ten Chrome/HTTP groups pass. Tests retain
true kinks and exclude a moved black-square distractor. In the 16-photo camera-6
snapshot, the pipeline produces 15 OK and one incomplete result; defect labelling
and production accuracy remain open. Initial common limit is the previous middle
6.3 px; source references, ROI and learned data are preserved.
[Workflow, tests and limitations](seam-reference-2026-11-24.md).

# Connected mask search for a weak seam — 2026-11-24

Context: the owner showed a fragmented seam plot and proposed a min/max mask
plus a path between endpoints. Camera-6 f80 confirmed native coverage 29.98%.
Decision: an explicit local Canny/DP method with observed edge residuals, real
mask preview and coverage/continuous-gap guards; activate only camera 6. Why:
independent row maxima lose the weak broad boundary, while global path evidence
can locate it without fabricating measured pixels in gaps. Native remains for
comparison. Raising tolerances or interpolating every missing point would hide
the detection problem and is not used. Tradeoffs: a second experimental method,
prefiltering/path bias and possible wrong-edge selection; small defects and
production quality remain unvalidated. Release, 22 CTest, eight JS suites and
nine Chrome/HTTP groups pass. On 16 available camera-6 frames coverage is
98.79–100%; four threshold exceedances require human labelling. Back up sources,
binary and profile; preserve geometric settings, references and learned data.
[Evidence, contract and limitations](seam-mask-2026-11-24.md).

# Fixed whole image and verdict during settings scroll — 2026-11-24

Context: the owner clarified that the earlier change did not keep the bucket and
inspection visible. The old wheel test allowed an oversized, scrolling left view.
Decision: fit the image to a fixed left viewport with a compact verdict and move
all tools, full result and seam plot into the right menu. Why: independent left
scroll still required losing the image to reach the result. Tradeoff: the image
scales to available space; narrow layouts stack the panes. Four existing UI suites,
syntax and Chrome/HTTP on a real photo passed, including full image + verdict,
wheel at both panes/boundaries, source ROI click, four layouts and unwrap. UI/docs
install without changing EXE or stored data; no new native/line tests.
[Behavior and limits](sidebar-seam-2026-11-24.md#follow-up-keep-the-whole-bucket-and-verdict-visible).

# Independent camera menu and native seam diagnostics — 2026-11-24

Context: scrolling settings moved the entire page; the owner also requested the
former seam visualization. The overlay renderer survived, but its per-row input
was dropped when the native seam adapter replaced the local detector.
Decision: give each camera column its own bounded scroll container; expose the
existing native fit's actual row diagnostics, restore the overlay graph, and add
a readable plot with tolerances and a shortcut to seam controls. Why: menu wheel
input must preserve the image position, and a display derived from aggregate
metrics could not show actual local defects. Re-enabling the legacy detector
would change decisions, so it is not used. Tradeoffs: separate left scrolling
for controls below the image; trace/rendering overhead has no timing guarantee.
Verification: Release, 21/21 CTest, eight existing JS suites, actual Chrome/HTTP
wheel/focus/layout/state checks and old/new equality on 4 real + 4 synthetic
inspections. Original data hashes are retained; line quality/deadline untested.
[Detailed behavior, implementation and limits](sidebar-seam-2026-11-24.md).

# Separate local-image mode — 2026-11-19

The owner requested their own files in the source cards. Add explicit upload mode
and per-camera controls in both input areas, sharing decode/render/inspection.
The separate mode prevents silent mixing with old server frames. Unique identities
protect replacements and late decodes; JSON stores metadata and files remain in
memory. Server persistence was unnecessary for this request. Tradeoff: reload
requires reselection; references stay unchanged. Sixteen actual-browser scenarios,
including PNG/JPEG, defects, missing/invalid inputs and decode races, pass.
[Decision and checks](local-uploads-2026-11-19.md).

# Source compensation before surface inspection — 2026-11-19

The same native-accepted files falsely rejected in the atlas. Replace global atlas
motion with independent source motion before warp, use profile ROI/exclusions
and an explicit per-source tolerance envelope, then retain one surface comparison.
Raising rejection thresholds or removing wide seam bands was not used. Position
2 still failed after motion/ROI alone; its profile tolerance removes the residual.
Manual reference-side position/scale controls address unsupported joins without
using current defects to recalibrate geometry. Tests confirm accepted positions
1–4 and injected interior/join defects. Tradeoffs: small changes within tolerance
and unchecked scope may be missed; native equivalence and full physical geometry
remain open. [Measurements and validation](atlas-quality-2026-11-19.md).

# 2026-11-19 — Remove ghosting and fit only supported reference overlaps

Context: the screenshot shows double text and inconsistent scale from averaging
roughly positioned cameras. Decision: a single-view cut display plus reference-only
ORB matching/RANSAC and bounded component fitting, saved with a reference signature.
Reject weak or unsafe fits; explicitly retain partial status. Why: hiding the error
with transparency does not align the surface, while fitting current frames can
erase defect evidence. A fixed fit also preserves reproducible source coordinates.
Alternative feature probes did not recover a reliable complete overlap graph,
so thresholds are not relaxed to claim full calibration. Checks: old geometry,
inspection/UI, the new transform suite and 13 actual-HTTP Chrome interactions.
Front 0/3 landmark error improves 38.47→2.96 px; the remaining joins are open.
[Method, actual observations and tradeoffs](reference-stitching-2026-11-19.md).

# 2026-11-19 — Make the inspection inputs visible before the result

Context: the owner cannot find the frame choice beneath the panorama. Decision:
add a compact top input block, explicit file names and per-camera navigation;
clarify the shared list ordinal and reference self-test. Keep preview selectors
synchronised through one frame handler and clear stale previews/results. Why:
large preview cards above the result would consume unnecessary vertical space,
while independent selection state could inspect different inputs than displayed.
Checks: syntax, four existing UI suites, nine actual-HTTP Chrome interaction cases
and 1440/1024/390px layouts. No algorithm or native data changes.
[Operator behavior and verification](frame-selection-2026-11-19.md).

# 2026-11-19 — Inspect one unblended developed surface

Context: the owner requested trying inspection through unfolding, beyond the
initial preview. Decision: form a fixed-ownership atlas, globally register its
current/reference versions, apply bounded robust brightness compensation and
measure connected differences at one canonical resolution. Gate the independent
bucket verdict on complete inputs, registration and coverage. Why: feathering
can cancel deviations; merely relabelling the old per-camera map would not inspect
one image. Exact calibration and a new native/PLC contract are outside this trial.
Defaults remain strict after measuring an optional 1 px relaxation; there is no
verified ground truth to justify suppressing every real-photo difference. Tradeoffs:
global registration/lighting cannot resolve per-camera deformation, and small
defects can be lost to blur/tolerance/area filtering. Checks: 13 controlled image
scenarios, 6438 geometry assertions, four old UI suites, syntax and 17 actual-HTTP
Chrome scenarios. Injected photo defect rejected at 0.701%; some real-photo frames
also reject and require review. No physical quality/timing validation or native
inspection change. [Parameters, observations and limits](surface-atlas-inspection-2026-11-19.md).

# 2026-11-19 — Make an independent bucket surface workspace

Context: the owner wants one scanned-looking image from the bucket views, a separate
tab for future inspection work, and visibility into each frame's transformation.
Decision: browser-side six-point boundary rectification with an approximate cylinder
projection, angular placement/feathering, per-frame strip previews, provenance and
coverage. Separate the two buckets; omit top views. Compare paired camera pixels
before blending with a maximum difference, while withholding an automatic verdict.
Why: native inspection must not inherit uncalibrated stitching artefacts, and simply
concatenating views retains their curvature. Exact cylinder/cone calibration needs
inputs currently unavailable. Browser-local recipes and GET-only APIs allow immediate
experimentation without rewriting saved detector settings. Compromise: seams need
manual adjustment; no registration/lighting correction or proven physical coverage.
Checks: 6438 core assertions, four existing UI suites, syntax, Chrome with the actual
HTTP backend/frames, missing inputs, import/export, pointer editing, job isolation
and three layouts. Native C++/machine cycle and defect accuracy remain unverified.
[Implementation, observations and limits](surface-unwrap-2026-11-19.md).

# 2026-11-16 — Keep inspection actions and batch counts in the camera header

Context: the owner wants the defect count after testing every camera frame and
quicker inspection actions. Decision: move existing buttons into the sticky header,
count REJECT frames from the current batch API and expose guarded Ctrl+Enter /
Ctrl+Shift+Enter actions. Keep NOT_INSPECTED and unknown/missing-reference results
separate, and retain the last batch per camera. Why: the batch API has no zone
counts; adding a backend contract solely for a UI summary is unnecessary. Shared
handlers prevent shortcut/button drift and duplicate toolbar requests. Ignoring
shortcuts during editing prevents accidental runs. Late replies cannot replace
another camera's results. Checks: syntax, four mock-DOM suites and headless Chrome
with real keyboard events at 1440/1024/390px pass. No detector/API/data change.
[Behavior, verification and remaining limits](inspection-header-2026-11-16.md).

# 2026-11-16 — Record the validated combined changes

Context: after reviewing the uncommitted changes, the owner requested recording
them without breaking existing behavior. Decision: commit the combined source,
tests, docs and preserved operating profile as one coherent, previously verified
unit. Why: adaptive geometry depends on its newer-core adapter and UI/settings
changes; separating them would leave intermediate revisions incomplete. Hashes
confirm no executable code changed after Release, 20/20 CTest and HTTP/UI checks.
All 14 protected data files still match the original backup. Only follow-up notes
are added now; staging checks verify the intended files and absence of conflicts.
The safety stash/ref remain. No push or runtime update is part of this commit.
[Checks and preservation](git-pull-2026-11-16.md).

# 2026-11-16 — Reconcile local adaptive ROI with current main

Context: the owner requested git pull with conflict resolution; local edits and six
untracked adaptive files existed. Decision: stash with a durable backup ref, pull
main to b0535b0, then integrate both feature sets through the newer immutable
per-inspection exclusion API. Preserve native ECC and bypass its second translation
only for already registered adaptive pixels. Keep local operating profiles and
learned metadata instead of another machine's paths, reference names and contours.
Why: replacing either whole side loses functionality; copying foreign contours
onto local references creates an unsupported correspondence. Both settings paths,
new defect rejection, exclusions, coverage masks and persistence are exercised.
Checks: Release, 20/20 CTest (adaptive 243 assertions), five HTTP/profile scenarios,
three mock-DOM suites and syntax. Hardware/Linux/browser remain unverified.
No commit, push, runtime restart or binary replacement. See [resolution, preservation and checks](git-pull-2026-11-16.md).

# 2026-11-09 — Follow the known reference surface

Context: the owner requested implementing adaptive ROI in the standalone test bed
to reduce false rejection when a turn reveals surface absent from the reference.
Decision: optional per-camera sparse feature correspondence, a bounded global
quadratic-horizontal/affine-vertical model, raw-image rectification and an explicit
checked-area mask. Compare the actual supported reference area and project visuals
to the current frame. Fail correspondence/coverage/seam availability explicitly.
Why: translating vertices with the old X/Y transform alone is equivalent to the
old alignment; freely moving a dense mesh or deleting unmatched patches can hide
defects. Full calibrated cylinder/cone geometry needs inputs not currently present.
Existing raw learned crops are inactive because their placement is not rectified;
learning is blocked rather than storing incompatible samples. Native mode remains
the default. Verification and limits: [task report](adaptive-roi-2026-11-09.md).

# 2026-11-06 — User-drawn inspection exclusion zones

Context: the operator needs to stop inspecting selected regions in the standalone
test bed. Decision: separate per-camera polygon holes, persisted in the current
profile, applied before scoring/normalisation, also skipping seam sections.
Why: overlay-only filtering leaves rejection active, and bounding-box suppression
can also hide defects outside the drawn shape. Keeping ROI separate preserves its
existing editor. The imported native core now has an explicit local extension;
no-exclusion behavior is checked against existing parity fixtures.
Checks: staged Release, 13/13 CTest; 800 frames/8621 parity checks; new HTTP/UI
exclusion tests plus old learning checks. Interactive browser/hardware unverified.
[Full behavior, tradeoffs, provenance and checks](exclusion-zones-2026-11-06.md).

# 2026-11-04 — Correct learned support after alignment

Actual saved camera-1 crop still rejected its own source frame: 70.729% vs threshold
60%, despite .999809 matching confidence. The source-position mask was translated
across a different primary-image edge after global alignment. Compute pattern support
at the matched reference position and defer the empty-difference guard accordingly;
retain source residual for shadows. Do not relax thresholds or ignore the whole bbox.
Verified actual frame score zero and new-defect rejection at scales 1/.73/.5, old-code
regression failure, main 8/8 and standalone 12/12 CTest plus HTTP. Existing data work.
[Details, limits and source lineage](learned-placement-fix-2026-11-04.md).

# 2026-11-04 — Automatic learned-region selection

Context: owner requested the main application's automatic region instead of manual dragging.
Decision: use the same raw-heatmap bounding/padding rule, computed alongside the local
inspection; save via version-only API and display the automatic rectangle with one click.
Why: the local UI only has a JPEG overlay; deriving bounds from its colors would be lossy.
Using stored raw heatmap bounds also keeps crop/version selection atomic. Empty maps
cannot silently train the entire image. Existing bbox API and learned data remain compatible.
Checks: Release, 11/11 CTest, automatic/existing HTTP, JS syntax and mock-DOM action,
visibility, invalid/stale input and camera-switch behavior. No manual browser verification.
[Details](automatic-learning-2026-11-04.md).

# 2026-11-04 — Sync all applicable production detector changes

Context: the main app advanced from 52aa31ea to boobs+pasha/20909141 while this test bed
still used the earlier snapshot and a local matcher hook.
Decision: import native core/service unchanged; adapt local settings/UI/diagnostics,
forward to native learning, keep all current dataset profile and learning paths.
Why: direct native calls and immutable provenance support parity; a second matcher
or renamed data namespace would diverge or discard existing operator work. Runtime
camera/Java/PLC changes do not belong to this file-based standalone app.
Validation: Release, ten native/local test targets, 800-frame parity (8621 checks),
HTTP learning, isolated migration against the previous executable, JS/mock-DOM checks.
Limits: no physical cycle/browser verification. Nine saved reference names already
refer to absent frames; identical fallback behavior is confirmed against the old app.
[Detailed report and tradeoffs](production-sync-2026-11-04.md).

## D22 - Moving normal shadows in the test environment (2026-11-02)

Problem: a learned shadow can move independently of print and outside the original saved rectangle.
Decision: add a local optional comparison hook; preserve native matching behind a switch. Search context is
separate from the changed-pixel application mask. Match a bounded smooth illumination residual independently
of printed texture; expose per-case diagnostics and camera-level search/shadow settings.
Why: merely increasing camera X/Y tolerance weakens all surface comparisons and does not explain failures.
Tradeoffs: bounded illumination adaptation can also accept a visually identical real defect; initial limits need
actual-frame tuning. Large/many cases cost CPU. Full-frame smoothing was replaced with local context smoothing.
Validation: six CTest targets, HTTP persistence/mode/diagnostic tests, mock-DOM drag/save/diagnostic test pass.
Synthetic 10-camera batch mean 82.34ms robust vs 78.83ms native; shadow false rejects 0/200 vs 200/200.
Real failing examples, physical timing and browser interaction unverified. See [local-learning-v2.md](local-learning-v2.md).

## D21 - Port complete detector 52aa31ea with region learning (2026-11-02)

Context: owner requested newer main-app functionality in the standalone harness.
Decision: vendor the complete pinned core and Service; adapt the existing UI/App and isolate new profiles.
Why: cherry-picking only learning against the old core would diverge from its sensitivity/filter/alignment prerequisites.
Reuse native persistence/comparison instead of reimplementing learning; Windows metadata replacement uses MoveFileExW.
Tradeoff: new profiles reset surface tuning, preserve reference/ROI/seam and leave old profiles available.
Validation: Release build, five CTest targets and isolated HTTP save/retry/restart/delete tests pass;
JavaScript syntax checked. Browser interaction, full-cycle timing and production hardware remain unverified.
Details and real-frame parity: [learning-port.md](learning-port.md).

# Decisions

## D20 - Local production-core mirror (2026-10-26)
Context: user needs to test the same inspection/settings as position-x-y in this local UI before deploying.
Decision: vendor the unchanged 885a79ed native core; use a thin unit/UI adapter, identical native seam and no edge verdict.
Native defaults/units/score replace the old local amplified score and working-pixel semantics. Preserve the existing UI.
Keep old configs/references intact; import scene geometry into a separate _position-x-y profile, with fresh native defaults.
Why: local outcomes must predict the source detector given the same images, ROI, settings and OpenCV build.
Consequences: no production repo/deployment change; native parity tests and provenance are required for updates.

## D1 - Build stack (2026-10-20)
Context: no C++ OpenCV on machine; Python OpenCV unusable; MSVC Build Tools 2022 present.
Decision: CMake + vcpkg manifest (vcpkg at D:\vcpkg), opencv4 minimal features (jpeg, png), cpp-httplib, nlohmann-json.
Why: one reproducible dependency flow, header-only web server keeps the app a single exe.
Consequences: first configure builds OpenCV (20-40 min); later builds are cached.

## D2 - Alignment strategy (2026-10-20)
Decision: only translation via cv::phaseCorrelate + a per-camera shift tolerance (px) applied in diff (min over neighborhood). No ORB/ECC.
Why: 500 ms budget for 10 frames; user said micro-shifts are minor and should be handled by a tolerance setting.
Consequences: rotations/large shifts are not corrected; flagged as reason `shift_exceeded`.

## D3 - Reference selection (2026-10-20)
Decision: reference per camera = earliest frame by folder name; can be re-picked from UI.
Why: user wants to emulate real inspection: first frame becomes reference, later frames are checked against it.

## D4 - First measurements (2026-10-20)
Console runner, 10 cameras in parallel via std::async, full-frame ROI, sens 0.5, includes JPEG decode: batch wall time 190-260 ms (budget 500).
Clean frames score ~0.00-0.05%. Synthetic defect (ellipse + line, ~0.5% of frame) scores 0.5-0.66% on all cameras and zones are localized correctly (also on overexposed cameras 6-9).
Known: cam 0 shows a tiny false zone on the bucket rim (sub-pixel/shift edge) -> an ROI polygon and/or higher shiftTolerance is the remedy, not code changes.
Open: sensitivity->threshold mapping (80..5) is a first guess, tune with real defects.

## D5 - Web UI and API (2026-10-20)
Decision: cpp-httplib server serves static files from <repo>/web (plain HTML/JS/CSS, no bundler) and a JSON API under /api. App (src/app) owns state; routes (src/web/routes.cpp) are thin.
Why: single exe, no Node toolchain, easy to iterate on the UI without rebuilding C++.
Consequences: the UI must be launched with cwd-independent paths (CD_SOURCE_DIR compile definition = repo root; override with --frames/--web/--port).
- Per-camera mutex in App::Cam guards reference/ROI/params/last result; the emulated stream and manual inspections serialize per camera, run in parallel across cameras.
- Config persisted to config/config.json (params, ROI, reference name; uploaded reference stored as config/ref_cam<N>.png). Every change autosaves.
- Frame names accepted by the API must exist in the camera's own listing (no path traversal). Reject images served only by plain file name from logs/rejects.
- Test aids: synthetic defect injection (global stream flag or per-run checkbox), "inspect all frames of camera", upload of an arbitrary frame/reference.

## D6 - Auto-ROI (2026-10-20)
Decision: blur -> Otsu -> open/close -> blob closest to centre and largest -> convex hull -> approxPolyDP (<=14 vertices). Only a proposal; applied then edited by hand.
Result: cam 0-5 get a plausible but too generous polygon (includes neighbouring bright objects at the left/bottom). Cam 6-9 (overexposed) get an almost full-frame polygon. Needs manual edit; improve only if the user asks.

## D7 - Heatmap rendering (2026-10-20)
Heatmap colours are normalised to the detection threshold (thr -> mid colour, 2*thr -> red); values below thr/2 are not painted. Otherwise JPEG/lighting noise paints the whole bucket.

## D8 - Findings on the real label shots (2026-10-20)
Setup: reference good1, ROI polygon over the bucket body (excludes lid reflections and neighbouring objects), sensitivity 1.0, reject threshold 0.1%.
- downscale 0.4: good2 0.00%, bad1 0.62%, bad2 0.38%, bad21 0.35% -> clean separation, ~60-110 ms per frame (single).
- downscale 0.6/0.8/1.0: bad scores grow (bad1 1.4/2.2/3.1%), good2 stays 0.00%, but time per frame grows 130/230/330-390 ms (single frame) - too slow for 10 parallel frames in 500 ms without enough cores.
- Without ROI, lid glare and a neighbouring object produce large false zones -> ROI is mandatory for this scene.
- Dark images: contrast of defects is low, sensitivity had to be at the maximum (diff threshold 5). Candidate improvement: contrast stretch by ROI percentile before diff (not done yet) so that sensitivity is meaningful across lighting.
- bad1 false zones along the label's left/right edges come from bucket rotation (translation-only alignment, D2). Candidate improvements: exclude edge band from ROI, or local/affine alignment.
- Added Inspector guard: frame size != reference size -> reason `size_mismatch` (no crash; verdict NO_REFERENCE).

## D9 - Benchmark: 10 cameras in parallel over all frames (2026-10-20)
Tool: `cppdetector --bench [--verbose]` (src/app/bench.cpp). Machine: 8 hardware threads. One batch = one frame per camera, 10 tasks via std::async.
- Camera dataset 960x803, downscale 1.0, ref = earliest frame, 19 batches x 10 cameras = 190 frames: total ~4.3 s, batch avg 225 / p95 255 / max 255 ms (with JPEG decode: avg 240 / max 287 ms). Budget 500 ms met with ~2x margin. 0 rejects (clean frames).
- Label shots 2448x2048 (reference good1, body ROI, sens 1.0, thr 0.1), 10 virtual cameras: downscale 0.4 -> batch avg 273-307 ms (OK); 0.5 -> 395-437 ms (OK, thin margin); 0.6 -> 592-653 ms (over budget). 30 of 40 frames rejected = exactly the 3 bad files x 10 cameras; good2 never rejected.
- A single frame alone takes ~60 ms (960x803) but ~210 ms when 10 run at once: the batch is CPU-bound (10 tasks on 8 logical threads, likely 4 physical cores). cv::setNumThreads(1) made no real difference.
- Next speed levers if needed: phaseCorrelate on a much smaller image (it is a full float DFT), avoid redundant float conversions, reuse buffers per camera, stable thread pool instead of std::async.

## D10 - Benchmark on frames36 (1224x1024, 10 cameras, 99 batches = 990 frames) (2026-10-20)
Defaults sens 0.5, no ROI, ref = idx 1 of each camera, 8 logical threads.
- downscale 1.0: batch avg 386 / p95 411 / max 490 ms (!thin margin; max with decode 431) - total 38 s for 990 frames.
- downscale 0.7: batch avg 191 / p95 241 / max 279 ms.
- downscale 0.5: batch avg 95 / p95 106 / max 115 ms (with decode up to 152 ms).
- Rejects at thr 2%: 199 / 178 / 160 of 990 (1.0 / 0.7 / 0.5) -> verdicts depend on downscale, so thresholds must be tuned at the downscale that will be used in production.
- Recommendation: run production at downscale 0.7 (or 0.5) for 1224x1024 frames; 1.0 leaves almost no margin to 500 ms.

## D11 - Integration into Defect Detector V3 (2026-10-20, planning only)
Decision: build a C++ drop-in replacement of analisSurface (same HTTP contract) using the CppDetector inspection core; no new features (no learning, FP zones, sub-zones). Details, contract facts and open questions: integration-in-main-application.md.
Why: the main app's Java orchestrator talks to analisSurface over HTTP + shared memory; a replacement is transparent if the contract is identical.
Status: reviewed branch core-dev-p; awaiting user approval before any code.

## D12 - Integration decisions approved by the user (2026-10-20)
Score scale `min(1, area%/5)`; only real settings (sensitivity, threshold, shift_tolerance, min_blob_area, inspect_scale) per camera profile; the orchestrator and the UI are adapted to cppAnalisSurface (isolated new Java client, new settings panel/proxy), legacy Python path left untouched behind `python_detector.backend`; one multi-threaded process; the module lives in the main repo `defect-detector-v3/cppAnalisSurface`; the user commits, Claude never commits there. Details and file list: integration-in-main-application.md.

## D13 - Java serialised requests per client (2026-10-20)
Context: `InspectPythonExecutor` used Semaphore(1) per client (Python/GIL). Decision: lane permits come from `python_detector.server_concurrency` (default 1 keeps Python behaviour). Why: a single C++ process must receive all 10 camera requests at once. Consequence: for cpp use `python_parallelism: 10` (see D16: 1 serialises the cameras), `python_server_pool_size: 1`, `server_concurrency: 10`, `python_request_parallelism: 10`.

## D14 - HTTP thread pool must exceed client connections (2026-10-20)
Finding: cpp-httplib serves one keep-alive connection per thread. With pool `workers+4` (8) and 10 Java connections, two requests waited the keep-alive timeout (5 s). Fix: pool `max(64, workers*4)`; CPU concurrency is bounded separately by the `workers` limiter. Do not shrink the pool.

## D15 - Inspector changes for the service (2026-10-20)
Per-scale prepared reference cache (inspect_scale arrives per request/profile); analysis restricted to ROI bounding box; shift estimation on a <=256 px thumbnail (cheap, subpixel via phaseCorrelate+Hanning); heatmap built on the downscaled image. Measured: 10 parallel full-size frames 152-179 ms (CppDetector's first version: 386 ms).

## D16 - python_parallelism = 1 serialised the whole detector stage (found 2026-10-20 from the user's log)
Symptom: with the cpp detector (38-44 ms per call) the 10-camera cycle still took ~680 ms: all cameras started together and captured in parallel (234-302 ms), but results finished one after another every ~40 ms (= one detector call), and `idle = total_ms - pipeline_ms` grew linearly (1, 45, 77, 112 ... 281 ms).
Cause: `PipelineCameraRuntimeService` creates the `stage-python` executor with `python_parallelism` threads (also the number of HTTP clients). My config.exemple set it to 1 ("one client per process") -> only one detector call at a time. My mistake in D13/integration doc.
Fix: `python_parallelism: 10` (= number of cameras processed at the same time). Expected cycle: capture of the slowest camera (~300 ms) + ~50 ms detection + decision, i.e. ~350-400 ms instead of ~680 ms. To be re-measured after the user's config change.
Rule: `python_parallelism` must be >= number of cameras whose frames can arrive together; `python_request_parallelism` is capped by `camera_parallelism`.

## D17 - cppAnalisSurface logging (2026-10-21)
Context: the user wants logs that let Claude tune the analysis (sensitivity, threshold, shift_tolerance, min_blob_area, inspect_scale, ROI) from real production data.
Decision: `cppAnalisSurface/logs/` (app root: nearest parent of the exe holding CMakeLists.txt; override `--log-dir`). `cas-YYYY-MM-DD.log` = events (start, reference/ROI/settings changes, errors, slow >400 ms, one summary line per product per minute). `inspections-YYYY-MM-DD.jsonl` = one record per inspection with settings, scale, shift + phase-correlation response, brightness gain/means, pixel threshold, diff mean/p99/max in ROI, blob counts, biggest dropped blob (near-miss), per-zone area and peak diff, timings incl. worker-slot wait and shm read, camera id parsed from `<product>#cam=<id>`.
Why sampling: 10 cameras every ~400 ms = ~25 records/s = ~2-3 GB/day if all are written. Rejects, near-misses (score >= threshold/2), requests >400 ms and all non-`/inspect-shm` calls are logged in full; calm frames 1 of 20 per product. Daily cap 500 MB for the jsonl, files older than 14 days are deleted at start.
Consequences: extra diagnostics are computed on every inspection (a few small OpenCV ops on the ROI box, histogram for p99); not part of the API response (C12 untouched). Verdicts depend on inspect_scale (D10), so the record always carries it.

## D18 - Label seam geometry check (2026-10-21)
Context: the seam (thin bright line along the label edge, camera 4 of frames36) must be straight; a kink in the middle = reject, the same kink near the ends = acceptable (tunable). Reference diff cannot express a position-dependent tolerance and the bucket pose changes between shots, so diff on the 2-3 px line gives false zones.
Decision: separate measurement, not a diff (src/inspect/seam.{h,cpp}). User sets two ends of the seam (original px) + search band. Per cross-section: coarse straight line from the ridge maximum, then left/right edge of the line at half height (sub-pixel). Each edge is fitted with a robust quadratic (line + cylinder curvature); deviation = residual. Tolerance by position: `tol_mid` in the middle, `tol_edge` within `edge_frac` of each end, first/last 3% not evaluated (line-end artefacts ~10 px). Reject if any |residual| > tolerance; reason `seam_deviation`. Frames where the line is not found (no label) do not reject by the seam (the main diff covers a missing label). Combined verdict = main diff OR seam; the primary reason is the main one, `seam` object is always in the result.
Evidence (python prototype, camera_4, 1224x1024): 80 labelled frames: edge residual 0.2-0.4 px; 20 unlabelled frames: seam not found. User examples: kink in the middle 3.7 px at t=0.43 (reject, ratio 3.7); end deviation ~3.4 px at t~0.04 (ratio 0.7 with tol_edge 5 -> ok); a straight seam 0.27.
Consequences: seam settings are per camera (config `seam`), UI card "Стык этикетки". The seam strip should be excluded from the diff ROI if it produces false zones. NOT yet compiled/tested on the build machine at the time of writing (no MSVC/OpenCV C++ on the dev box) - rebuild and check first. Not yet ported to cppAnalisSurface (would map to the `geometry_status` field of the Java contract).

## D19 - Seam check generalised to a polyline, label-edge (step) mode (2026-10-22)
Context: small defects on the label edge (a 3 px white tooth in the printed outline) show up as a local deformation of the edge line; checking its geometry like the seam (D18) finds them without reference diff, which is blind to such details when the pose changes.
Decision: `SeamParams.pts` = control points (>=2), a Catmull-Rom spline is the search axis. Mode `ridge` = D18 behaviour (one polynomial reference). Mode `step` = one edge (max signed gradient across the axis, parabola sub-pixel), `polarity` selects the wanted step direction, the reference is a LOCAL robust line fit in a sliding window `smooth_win` (px) - a global polynomial cannot follow an edge that is only approximately outlined and then every real bump drowns in the fit error. `skip` = segment numbers excluded from the check (static printed features that cross the edge, e.g. the vertical white stripe), with `skipMargin` px on both sides; skipped rows are also removed from the fits. `max_gap` rejects a too long continuous stretch without an edge (1 = off). Legacy `p0`/`p1` configs are read as two points. UI: "Взять из точек ROI" turns chosen ROI vertices into the line.
Evidence (frames36 camera 4, label top edge, 13 ROI vertices, polarity -1 = white outline -> blue, band 10, min_contrast 10): clean frames edge noise 0.4-0.6 px rms; f_0000010 has a tooth defect at t=0.617 -> deviation 4.8 px (ratio 3.2 at tol 1.5). 80 frames: f_0000010 is the only reject with tol_mid=tol_edge=1.5, max_gap=0.25, skip=[1] (the printed stripe at x~385). Without polarity the outline's outer edge (foam -> white) gives deviations up to 5 px along the foam: use polarity.
Limits: one tolerance for the whole line; no per-segment tolerances (skip is the only per-segment switch).
Update (2026-10-22): two independent zones per camera: `seam` (ridge, label seam) and `edge` (step, label edge), each with its own points, tolerances, skip list and verdict (`seam_deviation` / `edge_deviation`); response has `seam` and `edge` blocks, the overlay stacks one deviation graph per zone, logs/seam gets one file set per zone. The mode is fixed by the zone (the API ignores `mode`). An older config that has a step-mode `seam` is migrated to `edge` on load. UI cards are generated from one template (`LINES` in app.js).


## D20 ? Import production inspection and positioning into CppDetector (2026-11-13)
Context: the user explicitly requested transferring inspection and positioning from
Candymanzz/defect-detector-v3, boobs+pasha, into this test project.
Decision: pin eefefce4, copy the required core unchanged and wrap it with the existing
Inspector API. This avoids diverging algorithm implementations while retaining the
local test UI and seam/edge tools. Map score units, normalize ROI coordinates and
expose independent mm limits; use the production 0..1 sensitivity range.
Consequences: legacy sensitivity >1 loads as 1, min-blob units become original pixels,
position diagnostics no longer vary with downscale, and the source's >= threshold and
forced surface endpoints apply. No learned-sample/exclusion UI or label segmentation
is introduced. Release build, 5 CTest tests, 288 parity cases and settings restart
passed. Runtime not deployed. Details: [port report](production-inspection-port.md).

## D21 ? Resolve independently imported production cores (2026-11-13)

Merge ed170af / bf74c6b retained the newer eefefce4 core and incoming standalone
learning/exclusion harness. One canonical core avoids duplicate cas symbols and
keeps recent positioning/30mm fixes. Exclusions use the new Settings API; tests
retain their intent while adopting the native cache API and current limits.
Release build, 18 CTest targets, HTTP learning/exclusions and mock UI checks passed.
Both sides of the knowledge history are retained. [Report](merge-core-2026-11-13.md).

## D22 ? Confirmed label contour instead of adaptive shape trimming (2026-11-13)

User requested implementing the proposed reference contour + tracking approach.
Store a separately confirmed per-camera label_outline, verify its translated boundary,
compare only visible overlap, and reject unreliable position/boundary/coverage.
Do not reshape the mask from current defects. Clone per-frame masks to preserve cache.
Keep zero-sensitivity bypass. Reference replacement requires reconfirmation.
Release build, all 19 CTest targets and mock UI confirmation/deletion checks passed.
Synthetic cases cover exposed white background, shifts, defects and cache reuse;
physical-camera validation and guard-band blind spots remain explicit limitations.
[Details](label-tracking-2026-11-13.md).
# Per-camera label tracking switch (2026-11-13)

User requested a UI switch to compare inspection with and without label tracking.
Keep the confirmed contour and store a separate boolean, defaulting to true for
compatibility with existing confirmed contours. Disabled mode passes no contour
to the native reference, restoring the original ROI pipeline. Confirmation enables
the feature explicitly. This supports repeatable comparison without redrawing the
label or changing ROI. Tests cover native baseline equivalence, restart, camera
isolation, invalid values, and UI save failure/retry.

## Remove label perimeter guard (2026-11-13)

User observed missed small edge damage and explicitly requested zero extra inset.
Remove the 3 + comparison-tolerance mask erosion entirely; retain the geometric
intersection with the shifted visible ROI and existing validity checks. This exposes
the full valid edge to comparison, while blur/tolerance can again see background
near the edge. Do not claim guaranteed detection or absence of white-strip rejects.

## Shared comparison relaxation matching production (2026-11-13)

User requested the behavior in Desktop/detector-. Read its actual boobs+pasha
checkout bd9f704eade0adf9568b158b6efa1dc19bd15537, including DetectorSettingsPanel.tsx
and native inspector/settings. One UI slider controls X and Y together, 0..15 px,
step 1. Legacy asymmetric settings display their minimum; saves write both axes.
The comparison-envelope code already matches that source and is unchanged.
The local boundary-color gate has no equivalent there: retain its support metric
as diagnostics, but remove forced early rejection, letting surface differences
reach normal relaxed comparison and score. Position/coverage failure guards remain.
This deliberately removes a separate color-edge rejection path; it is not a claim
of automatic label segmentation or guaranteed detection of small edge damage.

## Fixed two-pixel label inset (2026-11-13)

User requested a small fixed 2 px guard after testing zero guard. Apply a rectangular
inset of two original-frame pixels per axis to the valid shifted overlap. Scale
using actual rounded work dimensions; round to the nearest analysis pixel. The
inset is independent of comparison relaxation and measured displacement. At 50%
it is 1 analysis pixel; very low scales can round it to zero. This protects a small
border while avoiding the old 3 + tolerance growth; defects inside it are excluded.

## Reduce fixed label inset to one pixel (2026-11-13)

User requested 1 px instead of 2 px. The inset is one original-frame pixel per axis,
independent of relaxation. Keep existing nearest-analysis-pixel rounding: at 100%
it is one working pixel, at 50% cvRound(0.5) is zero. This avoids silently expanding
the requested guard to two native pixels at half scale. Release application and
label test rebuilt; label_tracking_test passed, covering exact native mask, 50%
coverage, tolerances 0/3/5, shifted labels and defects.
