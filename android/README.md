# Iskra для Android

Порт повторяет настольную версию настолько, насколько это возможно:

- тот же интерпретатор Iskra (C11), собранный Android NDK;
- редактор кода с подсветкой системного моноширинного шрифта;
- кнопка **Запустить**, вывод программы и код возврата;
- открытие `.isk`-файлов через системный файловый менеджер;
- сохранение последнего текста между запусками;
- модули `import`, файлы, C-функции — всё работает;
- музыка `music.play` (WAV/MP3) через `MediaPlayer`, `music.wav` в assets;
- кнопки «Сохранить», «Примеры» (11 готовых программ) и «Поделиться»;
- стандартные модули (`strings`, `json`, `mathx`, `algo` и др.) встроены прямо
  в нативную библиотеку, поэтому `import strings` работает без внешних файлов;
- Rust-функции `rust.*` (хэши, base64/hex, сортировка, математика) доступны
  так же, как на ПК;
- встроенный Lua 5.4 (`lua.run`, `lua.eval`, `lua.call`, …) без `io`/`os`;
- строка состояния с числом строк/символов и версией;
- **настоящая графика raylib**: `gfx.*` рисует через EGL/OpenGL ES 2.0 на
  `SurfaceView`. Доступны 2D-примитивы, текст, FPS, тайминг и 3D
  (`begin3d`, `cube`, `sphere`, `cylinder`, `plane`, `grid`, `line3d`).
  Касание экрана — это `gfx.mouse_button(0)`/`gfx.mouse_x()`/`gfx.mouse_y()`.

## Безопасность

- `system()` на Android отключён и возвращает понятную ошибку.
- `load_plugin()` на Android отключён: приложение не грузит сторонние `.so`.
- `exit()` не убивает процесс, а пишет `[exit(code) ignored on Android]`.
- `music`, `Audio`, JNI и файловые вызовы обёрнуты в проверки/`try-catch`;
  ошибка загрузки нативной библиотеки показывается в консоли, а не роняет UI.
- Вывод программы ограничен 8 МБ, чтобы не переполнять память.
- `VM` (около 1 МБ стека значений) выделяется в куче, а не на стеке JNI-потока:
  иначе Android ронял приложение при первом нажатии «Запустить».
- `NewStringUTF` заменён на явную сборку UTF-16: эмодзи и любые байты в выводе
  больше не могут уронить JNI.
- `IskraApp` ставит обработчик падений до создания Activity и пишет
  `crash.txt`; при следующем запуске текст показывается в окне вывода.

## Что нужно

- Android SDK command-line tools.
- JDK 11+ (`javac`, `jar`, `keytool`).
- NDK (проверено на `26.1.10909125`).
- Rust с таргетом `aarch64-linux-android` — необязательно, но именно он даёт
  Rust-компонент в APK:

```powershell
rustup target add aarch64-linux-android
```

Установка компонентов SDK:

```powershell
$env:ANDROID_HOME = "C:\Android\Sdk"
& "$env:ANDROID_HOME\cmdline-tools\latest\bin\sdkmanager.bat" `
    "platform-tools" "platforms;android-34" "build-tools;34.0.0" "ndk;26.1.10909125"
```

## Сборка APK

Из корня проекта:

```bat
build_apk.bat
```

или напрямую:

```powershell
powershell -ExecutionPolicy Bypass -File android\build_apk.ps1
```

Скрипт:

1. собирает Rust-статическую библиотеку под `aarch64-linux-android` (если есть);
2. компилирует интерпретатор и JNI-мост в `libiskra.so`;
3. собирает Java-классы (`MainActivity.java`, `Audio.java`) через `javac`,
   переводит их в `classes.dex` через `d8`;
4. пакует ресурсы и assets (`music.wav`) через `aapt2`;
5. подписывает debug-ключом и кладёт готовый файл в `dist\iskra-android.apk`.

Нативная библиотека линкуется с `-Wl,-z,max-page-size=16384`, поэтому грузится
и на устройствах с 16-КБ страницами памяти (Android 15+).

Параметры (если SDK лежит в другом месте):

```powershell
powershell -ExecutionPolicy Bypass -File android\build_apk.ps1 `
    -SdkRoot "D:\Android\Sdk" -NdkVersion "26.1.10909125" `
    -BuildTools "34.0.0" -Platform "android-34"
```

## Установка

```powershell
adb install -r dist\iskra-android.apk
```

Или скопируйте `iskra-android.apk` на телефон и откройте файл.

## Структура

```
android/
  app/src/main/AndroidManifest.xml
  app/src/main/java/com/iskra/app/MainActivity.java
  app/src/main/java/com/iskra/app/IskraApp.java      обработчик падений
  app/src/main/java/com/iskra/app/Audio.java        MediaPlayer-обёртка для music
  app/src/main/assets/music.wav                     демо-музыка (копируется в кэш)
  app/src/main/res/values/strings.xml
  jni/iskra_bridge.c       JNI: запуск исходника, surface/touch/stop для gfx
  build_apk.ps1            сборка APK без Gradle
vendor/lua/src/             Lua 5.4.8 (без io/os/package/debug)
src/lua_bridge.c            мост lua.* для Iskra
rust/
  src/lib.rs               Rust-компонент (версия, будущие нативные помощники)
src/gfx_android.c           gfx на EGL + рендерер raylib (rlgl)
src/gfx_android.h           хуки surface/resize/touch/stop/shutdown
vendor/raylib_android/      rlgl.h + glad для OpenGL ES 2.0
```

## Размер

APK собирается только под `arm64-v8a`, без Gradle и без Rust `std` (`no_std`),
поэтому нативная библиотека и сам APK остаются небольшими — около **0.74 МБ**
(большую часть занимают демо-`music.wav` и рендерер raylib), заметно меньше,
чем Python или Godot для Android.

## Ограничения Android-порта

- Собирается только `arm64-v8a` (почти все современные телефоны). Для эмулятора
  x86_64 добавьте ABI в `build_apk.ps1`.
- Графика работает через `SurfaceView` поверх редактора: при запуске скрипта с
  `gfx.` редактор скрывается, а кнопка **Назад** останавливает цикл и
  возвращает код и вывод. Клавиатура/мышь не пробрасываются — только касания.
- `gfx.text` использует компактный шрифт 3×5: латиница, цифры и базовая
  пунктуация; строчные буквы печатаются заглавными, кириллица — как `?`.
  Для русского текста используйте SVG/файлы или `gfx.text` с латиницей.
- Если графический скрипт завершился сам (например, по `gfx.should_close()`),
  вывод и редактор возвращаются автоматически.
- `input()` читает из stdin, которого в приложении нет; используйте литералы или
  файлы. Для интерактивного ввода нужен отдельный диалог.
- `system()` отключён, `getenv()` работает в песочнице Android с ограничениями ОС.
- `exit()` не завершает приложение: в выводе появляется
  `[exit(code) ignored on Android]`, выполнение продолжается.
- Пути к модулям разрешаются относительно `main.isk` в кэше. Стандартные
  модули встроены в `libiskra.so`, поэтому доступны сразу; свои модули можно
  положить в кэш приложения или запускать программу одним файлом.
