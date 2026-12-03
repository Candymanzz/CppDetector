# Цветовое сравнение вместо чрезмерной чувствительности — 2026-12-03

**Последующее обновление:** [color + geometric](color-geometric-2026-12-03.md)
разрешает совместную работу и меняет описанную ниже первоначальную блокировку.
Цвет сохраняется отдельно после геометрического обучения яркости.

## Причина пересмотра предыдущей настройки

Пользователь показал ложные зоны по правому краю f_0000411 после настройки
серой «Н». На main/371db6d с локальными изменениями standalone CppDetector
проверена текущая camera6: sensitivity0.96, tolerance1px, threshold45. На момент
обращения пользователь также изменил photo на max_change1/radius32, adaptive
max_motion92/min_coverage0.78 и несколько точек ROI. Новые пользовательские ROI
и geometry limits сохранены; это не прежний неизменённый профиль настройки «Н».

Полный набор из73 архивных кадров показал, что прошлые13 изображений были
недостаточной проверкой. При текущей конфигурации 38 REJECT,31 OK,4 NOT_INSPECTED.
Восстановление прежней фотометрии само по себе не решило проблему: оставалось
26 REJECT. Эти кадры не размечены по всем физическим дефектам, но f_0000411
пользователь явно определил как ложное срабатывание.

Проблема поднятой sensitivity: слабый яркостный сигнал серого рисунка требует
порога, при котором начинают выделяться остаточные ошибки вдоль контура ведра.
Новый локальный paired режим на исходной задаче тоже оставлял строгие отличия
на тексте. Продолжать подгонять общий порог по одному рисунку оказалось
неустойчивым решением. Старый отчёт
[letter-h-tuning](letter-h-tuning-2026-12-03.md) сохраняется как история этой
ограниченной проверки, а не как действующая рекомендация.

## Реализация

Новая независимая галочка **«Дополнительно проверять изменение цвета»**:

- `comparison_color_enabled=false` по умолчанию;
- `comparison_color_threshold=8`, диапазон2..40, finite number;
- меньший порог повышает чувствительность к цветности;
- classic/adaptive выравнивание и проверяемые маски остаются прежними.

Подготовка BGR: resize до фактического native workSize, Gaussian5x5, OpenCV
8-bit Lab, затем каналы a/b без L. Reference chroma кэшируется при setReference,
если цвет включён; при другом inspect scale готовится вариант соответствующего
размера. Current использует уже rectified adaptive BGR либо тот же native
translation warp до resize/blur, что grayscale. Нормализация яркости/локальная
фотометрия grayscale не переписывает цветовые данные для этой проверки.

На a/b строится min/max envelope с текущими X/Y допусками сравнения. Источники
вне фактической ROI/exclusions/validReference маски исключены независимо от
галочки gray ROI guard. Считается евклидово расстояние до двухканального диапазона.
При distance > colorThreshold создаётся evidence, масштабированное к текущему
native pixelThreshold, затем используются прежние компоненты/min_blob_area/score.
Ни отдельного предсказания нейросети, ни нового критерия браковки не добавлено.
Проверка квадратов расстояний избегает sqrt для обычных неизменённых пикселей.

Цветовое evidence входит в strict-карту и повторно сохраняется после локальных
смещений, перед бюджетом. Поэтому paired/luminance relaxation не может занулить
уже обнаруженное цветовое отличие. Диагностические карты и счётчики отражают
объединённое яркостное/цветовое отличие; добавлены color_pixels/color_ms.
Ошибки цветового этапа дают comparisonComplete=false и
`color_comparison_error`, без успешного заключения с молча отключённым цветом.

Как и paired, цветовой эксперимент обходит все normal samples и запрещает их
добавление. Его включение отключает geo/neural; выбор geo/neural выключает color
и paired. Старые robust/shadow предпочтения и файлы образцов не удаляются.
Два новых метода color/paired могут быть включены совместно. UI показывает обход
образцов, отключает соответствующие настройки и сохраняет camera isolation и
rollback checkbox после неудачного PATCH. В выключенном режиме цвет не вычисляется.
Imported production core в этой задаче не менялся.

## Итоговая настройка только camera6

| Параметр | Значение |
|---|---|
| sensitivity | 0.60 |
| reject_threshold | 22 |
| shift_tolerance_x/y | 3/3 native px |
| min_blob_area | 20 пикселей |
| comparison_color_enabled / threshold | true / 8 |
| comparison_paired_enabled / budget_enabled | false / false |
| photometric enabled / max_change / radius | true / 20 / 64 |

Остались включены adaptive ROI, ROI guard, diagnostics, независимая проверка
положения; новые пользовательские ROI, exclusions и max_motion92/coverage0.78
сохранены. Понижение общей sensitivity выбрано по серии, при сохранении сильного
цветового сигнала рисунка, а не через исключение полосы у края. API подтвердил
неизменность остальных девяти камер и точек/исключений camera6.

## Данные и результаты

В этой проверке f_0000375 уже содержал серый крестик вместо прежней «Н».
Различие с сохранённым JPEG прошлой задачи заметили при просмотре overlay;
точный момент перерисовки не установлен.
Ни исходник на диске, ни архив не переписывались агентом. Проверены оба рисунка:

- **Исходная «Н»** из сохранённого untouched inspection JPEG предыдущей задачи:
  live REJECT/score100 при threshold22,701 цветовых пикселей, bbox `[585,138,29,91]`.
  Рамка охватывает оба штриха и перекладину.
- **Текущий крестик f_0000375**: live REJECT/score53.488,331 цветовой пиксель,
  bbox `[576,156,36,32]`. Это не результат для прежней «Н».
- **f_0000411 со скриншота**: live OK/score0, зон0.
- **Архивный f_0000375 без рисунка**: live OK/score0, зон0.
- **73 архивных кадра камеры6**, в изолированном HTTP-процессе с копией текущего
  профиля:69 OK, зон0;4 NOT_INSPECTED (`adaptive_registration_failed`,
  f_0000435/436/437/438). Неудавшееся совмещение не считается успешной инспекцией.

Это локальная проверка этих изображений, не оценка полноты/точности на размеченных
производственных дефектах. Понижение grayscale sensitivity может менять реакцию
на слабые ахроматические повреждения; тонкие цветовые детали меньше min_blob_area
тоже могут пропускаться. Lab a/b не обеспечивает полной инвариантности к теням,
цветной засветке или white balance. Цветовой envelope сохраняет компромиссы
min/max matching; строгая взаимно-однозначная транспортировка пикселей не добавлена.

## Проверки и время

- Release сборка;29/29 CTest прошли. После арифметической оптимизации повторно
  прошли5 целевых тестов (comparison unit/HTTP, native parity, adapter settings
  и inspection adapter).
- Unit: одинаковая grayscale яркость, разные цвета; color-off parity;
  обнаружение цветового рисунка; исключения; слабая нейтральная тень;
  сохранение evidence при paired и budget; native component scoring.
- HTTP: defaults, validation, color enable/off, чистый/цветной дефект,
  отказ обучения, restart persistence, camera isolation и geo/color transitions.
- Шесть прежних HTTP suite (native/automatic learning, exclusion, photo, feature,
  geometric) и четыре UI suite (startup/adaptive/header/exclusion) прошли.
- Интерактивный браузер не использовался; два live overlay проверены как PNG/JPEG.

Ryzen5 5600GT,812x592, OpenCV threads1. `comparison_benchmark IMAGE --color`,
десять Inspector на одном повторённом фото с синтетической тенью,2 warmup и10
измерений, diagnostics off: total comparison stage одной камеры median23.78ms,
max25.10ms. Batch median166.93->210.53ms, max215.19ms при включённом цвете во
всех десяти камерах. В live включена только camera6; её inspection ms107.33,
color_ms16.40 на текущем крестике. Это локальные замеры, acquisition/PLC/PNG в
benchmark не входят; общий дедлайн200ms для всех камер не подтверждён.

## Артефакты и состояние приложения

`artifacts/letter-h-followup-20261203/`: config/state/status до изменений,
src-before/web-before/CMakeLists-before, старый cppdetector-before.exe,
evaluation/base-gray/color-integrated/color-calibration/color-final JSON,
applied-settings, ctest/targeted-final/build logs и benchmark.json.
`original-h-live.json`/`original-h-overlay.jpg` описывают прежнюю «Н»;
`marked-live.json`/`marked-overlay.jpg` — текущий крестик;
`clean-f411-live.json`/overlay и `clean-pair-live.json` — проверки без рисунка.

Новый проверенный exe заменил стандартный build/Release/cppdetector.exe;
localhost:8081 снова запущен с frames36. Новая галочка присутствует в HTML;
новые JS asset версии color-20261203. Настройки применены с сохраняющимся
разрешением пользователя; основной проект не изменялся, commit/push не выполнялись.
