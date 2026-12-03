# Восстановление геометрических допэталонов — 2026-12-03

Пользователь не нашёл прежнюю галочку в `D:/Pj/CppDetector`.
В `main / 371db6d` geometric modules/tests лежали untracked, но не были подключены
к CMake, App/Inspector и UI. UI запрещал обучение при adaptive ROI. Это проверенный
исходный срез; причина исчезновения предыдущей интеграции не установлена.

Восстановлены сборка, per-camera `geometric_learning_enabled`, отдельный store,
canonical sample preparation и сравнение actual post-photometric gray. Захват
полного сырого rectified кадра, validity и scope закреплён версией инспекции.
Ручной bbox переносится pinned remap; автоматический строится по native anomaly
mask с padding. Прежние и нейросетевые нормы в новом режиме не применяются.
Сохранены cache, scope clipping, fingerprint, retry и предел 32 образца.

Галочка — **«Дополнительные образцы нормы»**, над MobileNetV2. UI включает adaptive
и выключает neural; прямой API требует adaptive. Выключение adaptive выключает
геометрический режим. Кнопка обучения доступна только при complete/pinned result;
stale/injected/неподтверждённая геометрия отклоняются. Доработаны диагностика и preview.

Проверки: MSVC Release/OpenCV 4.14, все targets; **27/27 CTest за 70.87 с**.
Geometric integration: same frame score 0 трижды, pose, дефекты внутри/вне scope,
ручная область, fractional ROI edge, fingerprint, restart/delete и capacity.
Geometric HTTP: save/retry/thumbnail/same/stale/injected/camera/mode/restart/delete.
Три mock-DOM suite — adaptive/startup/exclusion — и синтаксис JS проходят.
В UI suite проверена новая галочка и разрешение только complete geometric learning.
Интерактивный браузер, аппаратный цикл и новый benchmark не проверялись.

Тестовый сервер `http://localhost:8081` обновлён с прежними `--frames frames36`.
Start-Process отклонён автоматической проверкой; сервер запущен через управляемый
foreground exec. HTTP подтвердил галочку и поле API у всех камер. Эмуляция осталась
выключена. Пользовательский изменённый `config/config_frames36_52aa31ea.json`
побайтно совпадает с backup. Основной defect-detector и станок не менялись.

Backup исходников/config/executable/runtime:
`artifacts/geometric-restore-20261203-084053/`.
Логи: `artifacts/geometric-restore-{build,test,ctest}.log`.
Изменения локальные, без stage/commit/push. Untracked modules/tests нужно включить
в последующий пользовательский коммит вместе с tracked интеграцией.
[Устройство алгоритма](geometric-learning-2026-12-02.md).
