# HeavyMixMaster v1.0.0 (AU Plugin for Logic Pro)

Релизная версия Audio Unit плагина для полноценного сведения и мастеринга тяжелой музыки (архитектура **Satellite + Master Hub**).

## Ключевые возможности v1.0.0
- **10 ролей + изоляция проектов (Mix Groups A / B / C / D):** `Master Hub`, `Kick`, `Snare`, `Toms`, `Overheads`, `Bass`, `Riff Guitar 1`, `Riff Guitar 2`, `Solo Guitar`, `Vocals`, `Synth / FX`.
- **Калибровка входа (`Sensitivity` ±12 dB + `Auto-RMS`):** стабильная работа сайдчейна на стэмах любой громкости (от -24 dBFS до -2 dBFS).
- **Реальный баланс громкости (`Auto-Level ±3 dB`):** ползунки `Focus` могут одновременно управлять приоритетом частотного сайдчейна и плавно корректировать громкость дорожек.
- **Локальный контроль на каждом спутнике:** индивидуальный `Local Bypass`, `Duck Trim` (0–150%), `Output Trim` (±6 dB) и кнопка `DELTA (Solo Conflict)`.
- **Low-End Mono Maker (24 dB/oct M/S):** схлопывание саб-низа ниже заданной частоты (20–180 Гц) в моно на шине Master Hub.
- **Master Bus Chain:** VCA Glue + Soft Clipper (`Master Punch`) + Brickwall True-Peak Limiter (`Ceiling` -3.0…-0.1 dBTP).
- **Измеритель ITU-R BS.1770-4 LUFS & True Peak:** отображение `Short-Term LUFS`, `Integrated LUFS` (с кнопкой сброса) и `True Peak (dBTP)`.
- **Релизный интерфейс:** кастомный темный UI, живая матрица подключенных спутников, 16-полосный анализатор конфликтов и локального спектра, переключение языка **EN / RU**.

## Сборка и установка
1. Залейте файлы в репозиторий GitHub (ветка `main`).
2. Во вкладке **Actions** дождитесь завершения workflow `Build macOS AU Plugin` (включая автоматический тест `auval`) и скачайте артефакт `HeavyMixMaster-macOS-AU`.
3. Распакуйте и скопируйте `HeavyMixMaster.component` в `~/Library/Audio/Plug-Ins/Components/`.
4. Выполните в Терминале:
   ```bash
   xattr -cr ~/Library/Audio/Plug-Ins/Components/HeavyMixMaster.component
   killall -9 AudioComponentRegistrar
   ```
5. В Logic Pro повесьте плагин на **Stereo Out** (`Master Hub`) и на шины инструментов.
