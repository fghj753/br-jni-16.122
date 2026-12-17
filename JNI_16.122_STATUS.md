# JNI 16.122 — статус

## Что сделано
- JNI-проект вынесен в отдельный репозиторий: `https://github.com/fghj753/br-jni-16.122`
- Сборка настроена через GitHub Actions с **NDK r25c**, только **arm64-v8a**.
- Обновлены ARM64-оффсеты под `libblackrussia-client.so` версии 16.122:
  - функции из `offsets.cpp` и RPC-обработчики в `plugin/netrpc.cpp`;
  - глобальные data-оффсеты;
  - BuildID в `engine_profile.h`: `44 9b b0 ...` (16.122);
  - смещения зашифрованных API URL в `api_patch.cpp`: `0x511214`, `0x51126C`, `0x511291`.
- Серверный endpoint в `client_config.h` обновлён на `178.130.53.97:1161`.
- Добавлено полное логирование запуска/хуков/ошибок:
  - основной лог: `/storage/emulated/0/Android/media/com.br.top/br_jni_full.log`
  - лог крашей: `/storage/emulated/0/Android/media/com.br.top/br_jni_crash.log`
  - дубли в `Android/data/com.br.top/cache/` (`br_plugin.log`, `crashlog.txt`).

## Текущая проблема
- Игра вылетает на этапе проверки файлов / до окна ввода ника.
- Предыдущие версии JNI не оставляли логов, поэтому причина пока не установлена.
- В `game/crash_guard.cpp` была ошибка компиляции (`AppendFullLog` использован раньше объявления) — исправляется.

## Что нужно сделать сейчас
1. Пересобрать arm64-only через GitHub Actions (NDK r25c).
2. Установить новый `libplugin-arm64.so`.
3. Запустить игру и снять:
   - `/storage/emulated/0/Android/media/com.br.top/br_jni_full.log`
   - `/storage/emulated/0/Android/media/com.br.top/br_jni_crash.log`
4. По логу определить, на каком этапе падает:
   - `ValidateEngineBuild` / BuildID;
   - установка `DobbyHook` (адрес хука/status);
   - вызов ошибочного хука (`CNetGame::ProcessNetwork` / `CChat::AddDebugMessage` / RPC);
   - сигнал CrashGuard.
5. Исправить конкретный неверный оффсет 16.122 и пересобрать.

## Важно
- JNI-исходник 16.121 использовал адреса от другого билда 16.121 (BuildID `6cf7...`), поэтому часть оффсетов (особенно `CNetGame::*`, `Native::*`, JNI-хуки) перенесена по сопоставлению кода/символов и требует проверки по логу.
