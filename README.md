# Local lighting compensation — 2026-12-02

Enable **Локальная компенсация освещения → Компенсировать плавную тень перед
сравнением** to test mild local darkening without saving normal samples.
The per-result diagnostics show correction strength and processing time.
[Workflow, verification and limitations](docs/kb/photometric-2026-12-02.md).

# MobileNetV2 normal learning — 2026-12-02

In **Дополнительные образцы нормы**, enable **MobileNetV2: локальные признаки нормы**,
inspect a known-good false alarm, press **Дообучить**, and repeat inspection.
This mode has its own sample list; disable it to return to classic learning.
Install the pinned weights once with
`powershell -ExecutionPolicy Bypass -File scripts/setup-feature-model.ps1`, then rebuild.
[Design, verification and limitations](docs/kb/feature-learning-2026-12-02.md).

# Inspect the developed surface — 2026-11-19

**Развёртка ведра → Инспектировать развёртку** now compares a complete surface
atlas with its reference: global registration, bounded brightness correction,
defect regions and an experimental whole-bucket verdict. Missing/unsupported
control stays explicit. No C++ rebuild needed; refresh the page. Calibration and
real-defect accuracy remain open. [Behavior and verification](docs/kb/surface-atlas-inspection-2026-11-19.md).

# Bucket surface unwrap — 2026-11-19

Open **Развёртка ведра** (or `#unwrap`) for an experimental scan of one bucket's
side surface: source frames, editable curved boundaries, rectified strips and a
circular image. Includes reference differences, coverage and PNG/JSON export.
Geometry is approximate; automatic rejection is not enabled. Static UI change:
refresh the browser, no rebuild required. [Workflow, tests and limits](docs/kb/surface-unwrap-2026-11-19.md).

# Source updated — 2026-11-16

Pulled main/b0535b0 and combined the newer core and label contour controls with
local adaptive ROI. Local camera settings and learned cases are preserved.
Release and 20/20 CTest pass. Rebuild to run the merged source:
`powershell -ExecutionPolicy Bypass -File .\rebuild-and-run.ps1 -NoRun`.
[Resolution and checks](docs/kb/git-pull-2026-11-16.md).

# Adaptive ROI — 2026-11-09

«Настройка и тест» → «Адаптивный ROI» → «Следовать за знакомой поверхностью».
Зелёный контур показывает проверяемую поверхность, серый — непроверяемую часть.
Недостаточное сопоставление/покрытие выдаёт «Контроль не выполнен». Режим
включается отдельно для камеры; по умолчанию выключен. Образцы нормы в нём
не применяются. [Устройство, проверки и ограничения](docs/kb/adaptive-roi-2026-11-09.md).

# Inspection exclusion zones — 2026-11-06

«Настройка и тест» → «Зоны исключения инспекции» → «Нарисовать зону»: click
at least three points on the reference and press «Сохранить зону». Pink polygons
skip surface/seam inspection, persist per camera and can be removed individually.
[Behavior, checks and limits](docs/kb/exclusion-zones-2026-11-06.md).

# Learned boundary fix — 2026-11-04

Corrected the normal-region mask after alignment. Existing learned boundary samples
now apply at their matched position; no new sample or threshold change is required.
[Cause and checks](docs/kb/learned-placement-fix-2026-11-04.md).

# Automatic learning — 2026-11-04

Inspect a frame, then press «Дообучить»: the anomaly region is selected, highlighted
and saved automatically with the same 10 px margin as the main application.
No mouse rectangle is needed. [Behavior and checks](docs/kb/automatic-learning-2026-11-04.md).

# CppDetector — updated from production 20909141 (2026-11-04)

Includes camera-specific metric tolerances, upper-corner sensitivity and native robust
learning from the main application. Existing profiles/references/samples remain usable.
Build: powershell -ExecutionPolicy Bypass -File .\rebuild-and-run.ps1 -NoRun
Run: .\run.cmd
See [sync report, validation and existing data limitation](docs/kb/production-sync-2026-11-04.md).
The earlier README below describes historical snapshots.

# CppDetector: detector 52aa31ea

Updated 2026-11-02: includes additional normal regions, persistent cases, independent X/Y alignment limits,
and the complete C++ detector from main-app commit 52aa31ea.

Build: powershell -ExecutionPolicy Bypass -File .\rebuild-and-run.ps1 -NoRun
Run: .\run.cmd (opens the local UI with frames36).

Inspect a frame, then use «Выбрать участок» → drag a rectangle → «Сохранить как норму».
Repeat inspection to see the adjusted score. View/delete saved normal crops in the camera tab.
New settings are isolated in config/config_<dataset>_52aa31ea.json; existing profiles stay intact.
Details, test results and limitations: [learning-port.md](docs/kb/learning-port.md).

===================================+==++==========                 :.      .:.:      ====================+++=======================**+==
===================================+==+++========       ::.. .     ...     ..        -===================+**++=====================+**+=
===================================+===+++=======.        ..         .         .:-   :====================+**++++===================***+
==================================+==-+=+++=####*-:  .  ::.          ..        .--:  .=-=======****+-=====+++****++===================++
==================================+====+=+++#@@@@@@%+.  =+.:.. .  .- -+.  . .  ::-:  -#:-======#@@@+:-==+++++++****++===================
===================================+=#*+=+++=--=+*%@@%= -=:+-= =. -- =+= --.+..+---. =#:-=+++=-#@@@+:-==++++++++******++================
===================================+#@%++-+++==== :%@@@--====+=+=.++-=+=:===+=-...::-*#:=+++==-#@@@+:-====+++++++*******++++=======+====
===================================+*@@+::=+++=++= +@@@%:::-::.::-=++++=+=-.  .::--::%%=+***+++%@@@+:-=+++++++++++*********+++++++++++++
++++==============================++*@@=.:-++===++-+@@@@:---=-:..  ::=++- .:-:++---:+@@@@@@@@@@@@@@+:-=+++++++++++************+++******+
++++++++++=======================++++@@#.:--++++====@@@%:---==-==-::-=++=====++++---%@%==++++++%@@@+:-=++++++++++***********************
+**+++++++++++======================%@@@=:-==+++==-#@@@#:-=+++++++==+++==++++++++--#@@#:-=====-#@@@+:==++++++++++++*********************
++++++**+++++++++++===============+-*@@@%+---=+++=#@@@%::==++++++++++++=-=++++++=-+@@@#:=+***++#@@@+-=+*******+++++++*******************
***************+++++++++===========--+%@@@%#**+++++%%*:::=+++++++++++++=--+++++=--*@@@#:=+****+%@@@+-=+*********++++++++****************
*********************+++++++++++++=-=--+*%%@@@*+++++-:-=--+++++++++++=--=+++++=--=*@@@#-=+****+%@@@*-+***********++++++++++++***********
++************************++++++++++++==-------=+++=-===+==+++++++==----=:-++=---+++====+******+====++**********++++++++++++++++********
+++++**************************+++******++=====-+++++===+=+==+++++-:::::::-+=--:=+++++++************************+++++++++++++++++++++***
+++++++**************************************+++-++++====-+++-=++++=::::--==-:--++++++++*************************+++++++++++=+++++++++++
*****+*******************************************=++=-:-=+=+++--=++++======-::--+****++++++*************************++++++++++++++++++++
++++********************************************+=-::::::-==++=----=+===+=--:-:---=++*******+++++**********************+++++++++++++++++
*+++++++++*********************************+==-:......::.::-=++--:-----------::--------=---=**************************************++++++
*+++++++=========++***++********++++++++=-::::::::...:..:::::-==--:----------:--------==++-::=+**********++++**************+++++++++****
+#%%%%%%%%%%%%%%%%+=*%%%*=+****+*%%%%*-::::::::::::::::::.:.:::=+=----------===----=++++=-:::::-=+****+*%%%%%=++*******++*#%%@@@%%#*+=+*
+#@@@%%%%%%%%%@@@@=:+@@@*-=++++*%@@%+:::::::::::::::::::.....:.:=++==-----========+==--:::::::::::-=+++%@@@@@#-=+****++#%@@@%###%@@@@#==
+#@@@+.:-----:%@@@=:+@@@*:==+=*@@@%=:-====---:::::::::.::.:...:..--=======--------:::::::::::::::::::-+%@@#@@@*-=+**++%@@@#-:----=#@@@%=
+#@@@+:=++*++=%@@@=:+@@@*:==+#@@@#::=+++++++++=-::::::::.:.::.:==-=-=+==+===--::::::::::::::::::::::::::+*.#@@@+-++++#@@@#:-=+++++=*+===
=#@@@*-=+****+%@@@=:+@@@*:-=%@@@+.:=++++++++++++--:::::::::.::------:-=-=--::::::::::::::::::::::::::::::::-%@@%=-+++%@@@=-=+******+++++
:#@@@+:=+****+%@@@=:+@@@*:+%@@%=.::++++++++++++++---::-====-==------:::::::::.:::::::::::::::::::::::::::::-+%@@%-==+@@@@--=************
:#@@@+..:-----%@@@-:=@@@++%@@%-:-+-+++=++++++++++=-==++=++++-:-----:.::::::...::::::::::::::::::::::::::::=**%@@@%---%@@@=-=+*******++++
:#@@@+..::::::%@@@- =@@@%@@@#:-==+#++==++++==+===++=++=-=+++=:---:::::::::::.:::::::::::::::::::::::::::::=%@@@@@@#:-*@@@#-=+++===+%%%#=
:#@@@+..::::::%@@@- =@@@@@@+ .:::=%++++++++++++===++=++===++=:----:::::::::::::::::::::::::::::::::::::::=+-==-%@@@+::#@@@%=-:--=+%@@@+:
:#@@@+..::::::%@@@-.=@@@@%=.::--:-++++++++++++=++=-==+++=+++=-:-:-:--:::::::::::::::::::::::::::::::::::=++-:::-%@@%-..=%@@@@%%%@@@@%= .
-*###=:-=====-##**-:=****-.:-----=+++++++++++==+++==++++==+++-::--:.:::::.:::::::::::::::::::::::::::::=+++-===-+****:.-:-+*#####*+-:--:
++=====++++++==---------:-------++++++++++++-+++++=++++++=++=--:---::::::.:::::::::::::::::::::::::::-+++++-----:::::::---:...:::--==+=-
++++++++++++++++++++++++=+++++==++++++++++==:=+++++=++++++-+---:----::::::.::::::::::::::::::::::.::=+++++=:=--:-+++++=-=+=+++===+++++--
--++++++++++++++++++++++++++++=++++++++=+==+--=+++++=====--:-----===--:::::::::::::::::::::::::::.:=++++++=+*+=++*****++*++++=+++++**+=+
:::::-+++++++++++++++++++++++==++++++++===++--:=++==-:----::---:---:--:------:::::::::::::::::::::-+++++=-++*+++++=++++++++=====++**++++
=:....-****+++++++++++=+==+=---++++====++++=---:------:---------:--::-----:::.::::::::::::::::::::=++++++---==-:::-:==::-+==---=+++==++=
