# Проверка вчерашних функций — 2026-12-03

Пользователь запросил проверить остальные функции после восстановления геометрии.
Проверены `main / 371db6d` с локальными правками, CMake, adapter/API/UI bindings,
живой `localhost:8081` и отдельные тестовые серверы. Исходники алгоритмов и
пользовательский профиль в ходе этой проверки не изменялись.

## Наличие функций

| Функция | Сборка и путь исполнения | API/UI |
|---|---|---|
| Adaptive ROI | adaptive_roi → Inspector | HTTP 10 камер и mock DOM проходят |
| Локальное освещение | photometric callback после global normalization | HTTP shadow/defect/cap/persistence проходит |
| MobileNetV2 | feature_learning, OpenCV DNN, callback | HTTP unseen normal/new defect/store lifecycle проходит |
| Геометрические нормы | восстановленные geometric_learning/store/callback | geometric HTTP проходит |
| Прежнее/автоматическое обучение | production matcher и App learning | оба HTTP suite проходят |
| Исключения | маски в positioning/comparison/learning | HTTP и UI suite проходят |
| Стык | native cas::measureSeam / mask / reference paths | сохранены; 27 CTest предыдущего завершающего прогона включают seam tests |

Все семь script assets страницы возвращают HTTP 200. Четыре переключателя
adaptive/photo/geometric/neural присутствуют в реально отдаваемом HTML.
MobileNet ONNX существует, SHA256 совпадает с закреплённым:
`c0c3f76d93fa3fd6580652a45618618a220fced18babf65774ed169de0432ad5`.
Старый `src/inspect/seam.cpp` не включён в target намеренно: native seam берётся
из импортированного production core, mask/reference — из связанных local modules.
Дополнительных потерянных подключений вчерашних функций не обнаружено.

Режимы не обязаны быть одновременно активны. На момент snapshot только camera_1
имела adaptive/photo=true; geometric/neural=false у всех камер. MobileNet не
применяется при adaptive ROI; canonical geometric learning — отдельный режим.
Снятая в профиле галочка отличается от отсутствующего подключения алгоритма.

## Обнаруженная проблема текущего профиля

В `config/config_frames36_52aa31ea.json` ROI выходит за границы текущего эталона
у камер **0, 2, 3, 4, 5, 8, 9**. Пример camera_0: эталон 780×588,
6 из 10 точек ROI выходят за размер (координаты до 952×826).
В изолированной копии реального профиля `existing_profile_test.cjs` воспроизводит
HTTP 400 `roi point outside image` при сохранении одной чувствительности:
`App::setCamera` проверяет весь унаследованный контур при любом PATCH.
Это может блокировать включение галочек на указанных камерах.

Сравнение с runtime/config backup **до восстановления геометрии** подтверждает
те же ROI и размеры на всех семи камерах. Новый код геометрии не создал это
несоответствие. Текущий config побайтно совпал с pre-restore backup и не менялся
в ходе аудита. Автоматическое масштабирование/обрезание/очистка не выполнялись:
без подтверждения исходной координатной системы это изменило бы область контроля.
Нужно согласовать контуры с выбранными эталонами, затем повторить profile test.

## Проверки и артефакты

- Семь HTTP suite: photometric, feature, adaptive, geometric, http_learning,
  auto_learning, exclusion — passed. Adaptive: 50 проверок кадров, 40 валидных
  совмещений, 9 NOT_INSPECTED и 1 NO_REFERENCE; проверяется корректный отказ,
  а не утверждается, что все изображения пригодны для контроля.
- Восемь JS suite: adaptive UI, startup, exclusions, inspection header,
  unwrap core/inspection/source/stitching — passed.
- Existing profile test — **failed**, причина ROI указана выше. Это отдельный
  реальный дефект данных/валидации, а не потеря алгоритмического модуля.
- Первая команда adaptive HTTP была вызвана без обязательного пути JSON-отчёта
  и завершилась ошибкой writeFileSync после сценариев; правильный повтор прошёл.
- Полный CTest не повторялся: в том же C++ исходнике/бинарнике уже пройдены 27/27
  в предыдущей задаче; здесь добавлены проверки HTTP/UI и реального профиля.

Артефакты: `artifacts/geometric-audit-live.json`,
`artifacts/geometric-audit-invalid-roi.json`,
`artifacts/geometric-audit-adaptive-http.json`.
Тесты работали с временными data dirs, живой профиль не переключался.
Аппаратная точность и performance deadline этой проверкой не подтверждаются.
