# Состав переноса в основное приложение — 2026-12-07

31 пункт сверены с test-15/85a38c2d: значительная часть surface/цвета/стыка уже
там. Приоритет оставшегося: частичные записи, новые ускорения, отчёты, offline
подбор. Контур частично в metadata; DNN/развёртка отдельно. Аудит read-only,
без повторных замеров, изменений профилей или deployment.
[Полная матрица и доказательства](D:/Pj/dd-v3-gitlub/defect-detector/knowledge/analis-surface/2026-12-07-cppdetector-port-inventory.md).

# Камера1 и заполнение разметки из инспекции — 2026-12-04

Годный/Брак подставляются из проверки, ручные правки приоритетны. Поиск выходит
из плато одиночных изменений.36 CTest проходят. На20 отметках камеры1 лучший
из128 вариантов:0 ложных/1 пропуск160; на всех99 остаются5 отказов/8 неполных.
Неполный вариант не применялся, рабочий профиль сохранён;8081 обновлён.
[Факты, изменения и ограничения](camera1-tuning-prefill-2026-12-04.md).

# Автоматический подбор по отметкам оператора — 2026-12-04

Новое окно:20 кадров на странице, годный/брак с областями, фоновый поиск,
сравнение ошибок/времени, конфликты и явная кнопка применения к камере.
36 CTest проходят. На92 кадрах камеры3 в sandbox:0 ложных/0 пропусков,
76.58мс; рабочий профиль reject10 сохранён, сервер8081 обновлён.
[Работа оператора, устройство, доказательства и ограничения](auto-tuning-2026-12-04.md).

# Исправлено автосохранение старой формы — 2026-12-04

Вернувшиеся tolerance3/color8 давали одинаковые17 отказов на старой и быстрой
сборках. Теперь сохраняются только отредактированные поля с очередью камеры.
Восстановлены5/12, после отдельной проверки выбран reject10:90 годных OK,
нарисованные103/104 REJECT. Живой прогон84мс, CLI77мс;5 UI suites проходят.
Обновить открытую страницу для нового JavaScript.
[Причина, доказательства и проверки](parameter-autosave-2026-12-04.md).

# Камера 3: анализ159→77мс — 2026-12-04

Прямая/SIMD геометрия, кэш цвета, сокращение CC/пустой heatmap и4 потока
в UI launcher. Три полных прогона и48 проб сохраняют оценки/зоны;32 CTest
проходят. HTTP wall около99мс, полный пакет10 камер не укладывается в500мс.
Сервер8081 обновлён. Рисунки на103/104 подсвечиваются, но score14.44/13.26
ниже действующего reject21.
[Устройство, замеры, запуск и ограничения](camera3-performance-2026-12-04.md).

# Камера 3: 0/92 ложных отказов — 2026-12-04

Текущая серия подтверждена владельцем как норма. После настройки color12 /
tolerance5 и двух геометрических норм — 92 OK вместо 22 REJECT; sensitivity.85
и порог21 сохранены. Повторный CLI/живой API проходят; встроенный дефект92/92
обнаружен. Четыре слабые локальные пробы остаются пропущенными.
[Настройки, выборка, альтернативы, проверки и ограничения](camera3-false-rejects-2026-12-04.md).

# Числовые отчёты инспекции — 2026-12-03

Пакетный запуск без изображений: `scripts/run-inspection-report.ps1`.
JSONL содержит координаты и геометрию аномальных областей, контраст,
диагностику позиционирования/обучения/шва; отдельная сводка показывает
вердикты, причины и распределения времени. [Запуск и значения полей](numeric-inspection-report.md).

# Цвет + геометрические допэталоны — 2026-12-03

Совместные галочки разрешены: допэталоны меняют яркостную карту, цвет возвращается
до итогового score. Кнопка дообучения доступна с прежними guards; цветовые отличия
не обучаются grayscale-образцами. Проверены сохранение нормального варианта,
новый цветовой дефект в той же зоне, restart и реальная пара «Н»/чистые кадры.
30/30 CTest прошли; localhost:8081 обновлён, на camera6 обе галочки включены.
[Контракт, проверки и ограничения](color-geometric-2026-12-03.md).

# Цветовой контроль и исправление ложных зон на краю — 2026-12-03

Предыдущая высокая чувствительность не выдержала проверку расширенной серии.
Добавлена отдельная галочка цветности, default off; на camera6 включена с
threshold8, grayscale sensitivity0.60. Исходная «Н» и текущий серый крестик
обнаруживаются, f_0000411 проходит без зон. Из73 архивных кадров69 OK без зон,
4 остаются NOT_INSPECTED по совмещению. 29 CTest прошли; известны ограничения
цветности/скорости. [Решение, настройки и доказательства](color-comparison-2026-12-03.md).

# Серый рисунок «Н»: настройка камеры 6 — 2026-12-03

С разрешения пользователя настроен порог/чувствительность и classic envelope:
нарисованный f_0000375 теперь REJECT62.571, оригинал без рисунка OK0; ещё12
архивных кадров проходят порог45. Paired/budget выключены только на камере6.
Выделяется часть штриха; цветовой контроль пока отсутствует.
[Настройки, причина пропуска и ограничения](letter-h-tuning-2026-12-03.md).

# Контролируемое ослабление с отдельными галочками — 2026-12-03

Добавлены согласованное локальное сравнение, защита от envelope вне ROI,
локальный бюджет, три диагностические карты и независимые допуски положения.
Все пять флагов default off; paired обходит образцы нормы. 29 CTest, семь старых
HTTP и восемь JS suites прошли. Текущий config сохранён; старая проблема ROI
остаётся. [Поведение, ограничения и измерения](comparison-2026-12-03.md).

# Аудит остальных функций и проблема ROI — 2026-12-03

Других потерянных подключений вчерашних функций не найдено. Семь HTTP и восемь
JS suite проходят. Но profile test выявил ROI вне размеров текущих эталонов у
камер 0/2/3/4/5/8/9: это блокирует сохранение настроек с HTTP 400. Несоответствие
существовало до восстановления геометрии; контуры не изменялись автоматически.
[Проверки, настройки и открытая проблема](feature-audit-2026-12-03.md).

# Геометрические допэталоны снова подключены — 2026-12-03

Восстановлены CMake/App/Inspector/UI bindings. Галочка расположена в
«Дополнительные образцы нормы», над MobileNetV2. localhost:8081 обновлён;
user config сохранён. 27 CTest, geometric HTTP и три UI suite проходят.
[Проверки и резервная копия](geometric-restore-2026-12-03.md).

# Local lighting compensation — 2026-12-02

Optional bounded local gain/bias correction before native pixel comparison, without
normal-sample training. Per-camera controls and result diagnostics; classic mode
remains available. [Design, checks, timing and limits](photometric-2026-12-02.md).

# MobileNetV2 local normal bank — 2026-12-02

Optional independent normal-sample store and fixed local feature matching, with a
native-detail guard and bounded tile count. Historical no-ML restriction is amended
by the owner's explicit experiment request. [Design, workflow, checks and limits](feature-learning-2026-12-02.md).

# Width events and actual inspection settings — 2026-11-24

Both bottom/SVG plots now separate side deviation from width; the extra
worst-side source line is removed. Short changes are orange, enough-length
events red. Used settings and stale-result feedback are explicit. [Diagnosis, behavior and evidence](seam-plot-2026-11-24.md).

# Both mask boundaries and width — 2026-11-24

The owner returned to mask/path development. One surviving edge no longer
hides loss of the other; cross-sections check both sides and width independently.
23 CTest, eight JS suites and nine Chrome/HTTP groups pass, including two real
reference paint uploads. Original photos need labelled calibration. [Method, evidence and limitations](seam-pair-2026-11-24.md).

# Seam captured on reference, one tolerance — 2026-11-24

After the owner identified a jump to a black square, camera 6 now uses a frozen
reference boundary with one uniform source-pixel tolerance. Shape/identity no
longer refit on each current image. Capture/persistence/invalidations and real
photo checks pass; f92 remains explicitly incomplete.
[Workflow, implementation and limits](seam-reference-2026-11-24.md).

# Connected seam mask — 2026-11-24

New opt-in mask/path search detects the weak camera-6 seam along 98.79–100% of
16 snapshot frames, instead of fragmented native bright-ridge samples. There is
a real mask preview and explicit incomplete-control handling for lost/gapped
paths. Four deviations remain unlabelled. [Method, checks and limits](seam-mask-2026-11-24.md).

# Camera sidebar and seam visualization — 2026-11-24

Follow-up: the whole image and compact verdict now remain fixed on the left;
all tools, detailed results and seam plot scroll inside the right menu. Real
photo/wheel/ROI/viewport checks and four UI suites passed.
[Correction and checks](sidebar-seam-2026-11-24.md#follow-up-keep-the-whole-bucket-and-verdict-visible).

Camera settings now scroll independently from the image/document. Native per-row
seam diagnostics restore the old overlay graph and drive a readable plot with
tolerances, overshoots, gaps and exclusions. [Workflow, cause and checks](sidebar-seam-2026-11-24.md).

# Local images in the unwrap workspace — 2026-11-19

Use **Свои изображения** or **Загрузить фото** for each camera. Uploaded files
drive previews, the panorama and existing inspection; missing cameras remain
explicit. Files stay in browser memory, with current profile references retained.
16 real Chrome/HTTP scenarios and 3 layouts pass.
[Workflow, validation and lifetime](local-uploads-2026-11-19.md).

# Atlas false rejections — 2026-11-19

Sources now align independently before unwrapping, with camera ROI/exclusions
and explicit profile comparison tolerance. Accepted positions 2–4 no longer
reject at the unchanged area threshold; injected defects remain detectable.
Manual seam position/scale controls are available. Full automatic geometry
remains partial. [Evidence, implementation and limits](atlas-quality-2026-11-19.md).

# Reference alignment and clear seams — 2026-11-19

The unwrap display uses one view per pixel, removing overlap ghosting. A local
reference-only ORB worker fits supported camera overlaps and explicitly marks
partial/failed joins. Bucket-1 front views 0/3 improve; a complete calibrated
panorama is still open. [Behavior, measurements and limitations](reference-stitching-2026-11-19.md).

# Frame selection at the top of the unwrap workspace — 2026-11-19

**Кадры для инспекции** now shows four per-camera file lists before the result,
with previous/next, explicit filenames and a shared frame-number control. Source
previews and reference mode remain synchronised. [Workflow and checks](frame-selection-2026-11-19.md).

# Whole-surface atlas inspection — 2026-11-19

The unwrap tab now inspects one developed surface: fixed camera ownership without
feathering, global registration, bounded brightness correction, connected defect
regions and an experimental bucket verdict with coverage/failure guards. There
are aligned/control-reference views and a JSON report. [Pipeline, tests and actual observations](surface-atlas-inspection-2026-11-19.md).

# Bucket surface unwrap — 2026-11-19

New **Развёртка ведра** tab: separate product groups, editable surface boundaries,
raw-to-rectified previews, circular image, source provenance, coverage and exploratory
reference differences. Browser recipes and PNG/JSON export are separate from native
profiles; no automatic defect verdict. [Workflow, geometry, checks and limits](surface-unwrap-2026-11-19.md).

# Camera inspection toolbar — 2026-11-16

The sticky camera header shows the last whole-camera defective-frame count and
separate incomplete/error counts. It contains both inspection buttons and
Ctrl+Enter / Ctrl+Shift+Enter shortcuts. [Behavior and checks](inspection-header-2026-11-16.md).

# Current combined source — 2026-11-16

main now follows origin/main b0535b0. Its eefefce4/ECC512 core and confirmed-label
tracking coexist with the local adaptive ROI extension. Local camera settings and
five learned cases are preserved. Release and 20/20 CTest pass; see [resolution, preservation and checks](git-pull-2026-11-16.md).

# Label contour tracking ? 2026-11-13

[Confirmed contour, exposed-bucket masking and verification](label-tracking-2026-11-13.md).

# Adaptive reference ROI — 2026-11-09

Optional per-camera feature correspondence, bounded smooth geometry, checked-area
mask and explicit incomplete-control verdict. Old profiles default to off; learned
normal crops are inactive in this mode. [Operation, implementation, checks and
limits](adaptive-roi-2026-11-09.md).

# Inspection exclusions — 2026-11-06

Draw polygon zones in the camera setup to skip inspection inside them. Exclusions
are persistent per-camera holes in ROI and also apply to the seam.
[Behavior, reasons, checks and limits](exclusion-zones-2026-11-06.md).

# Learned pattern support — 2026-11-04

Pattern support is now computed against the primary reference at the matched placement,
rather than translated from its original bbox. This fixes normal edge regions that
continued to reject after learning. [Details and validation](learned-placement-fix-2026-11-04.md).

# Automatic learning — 2026-11-04

The current UI uses one «Дообучить» button and automatically encloses all nonzero
raw heatmap pixels with 10 source pixels of padding, matching the main application.
The inspected version pins the source crop. Manual selection notes below are historical.
[Implementation, compatibility and checks](automatic-learning-2026-11-04.md).

# Current update — 2026-11-04

Native core/service are now pinned to main-app 20909141. The production robust matcher
replaces the local callback hook; metrics, upper corners and sensitivity-zero seam
behavior follow production. Existing data paths remain compatible. Read
[the authoritative sync report](production-sync-2026-11-04.md) for current behavior,
validation and the pre-existing missing reference names. Older sections below are history.

Current experiment (2026-11-02): [local-learning-v2.md](local-learning-v2.md) adds independent search,
masked application, moving-shadow comparison and per-case diagnostics. Native matching remains selectable.

Current update (2026-11-02): core/service pinned to 52aa31ea, with region learning and independent alignment controls.
Read [learning-port.md](learning-port.md) and [native provenance](../../src/production/SOURCE.md).
The earlier snapshot descriptions below are historical.

# Knowledge Base (for Claude)

Current backend (2026-10-26): branch 123 mirrors position-x-y native core 885a79ed; see algorithms.md and
src/production/SOURCE.md first. Old score/working-pixel/edge notes below are historical. Use the separate native profile.

Purpose: before changing or adding anything, read the relevant file here to learn what may be changed,
what must not, and why a decision was made. Written in English, split by topic. Update immediately
after every significant decision.

| File | Content |
|---|---|
| architecture.md | modules, data flow, threading |
| decisions.md | decision log (ADR style: context -> decision -> reason -> consequences) |
| algorithms.md | inspection algorithm, parameters and their effect |
| constraints.md | invariants / things that must not change, with reasons |
| data.md | datasets (frame/frame, frame/frames36, frame/test-pr-ph) and per-camera peculiarities |
| integration-in-main-application.md | porting the inspection core into the main app (Defect Detector V3 / analisSurface): contract, plan, change log of every integration step |
| changelog.md | what changed and when |

Rules:
- Never use Python, legacy services or the old result.json/heatmap.u8 files as input or reference for CppDetector itself (user's explicit wish: build from scratch). The exception is the integration work, where the Python analisSurface API is the contract to reproduce (see integration-in-main-application.md).
- A decision without a recorded reason is not a decision: always add "why".
- Every integration action is logged in integration-in-main-application.md (section Change log).

Current surface algorithm (2026-11-13): [production inspection port](production-inspection-port.md).
