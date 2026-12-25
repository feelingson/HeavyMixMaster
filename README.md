# HeavyMixMaster v1.1.0 (AU Plugin for Logic Pro)

Audio Unit плагин для полноценного сведения и мастеринга тяжелой музыки (архитектура **Satellite + Master Hub**).

## Новое в v1.1.0
- **Palm-Mute Tightener:** встроенный динамический self-ducking нижней середины (110–250 Гц) на рифф-гитарах (`Riff Guitar 1/2`), подсушивающий палм-мьюты без истончения открытых аккордов.
- **2x / 4x Oversampling на Master Bus:** полифазная IIR передискретизация вокруг `MasterGlueClipper` и `TruePeakLimiter` для чистого среза пиков без алиасинга на высоких LUFS (с корректной компенсацией задержки `setLatencySamples`).
- **Transient Shaper (`Drum Punch` + `Tail Control`) на барабанных спутниках:** раздельное управление хлёсткостью атаки и длиной хвоста на `Full Drums`, `Kick`, `Snare` и `Toms`.
- **Phase Correlation Meter (`Full Mix` и `< 150 Hz`):** двойной измеритель фазовой корреляции (-1 … +1) в Master Hub.
- **Loudness-Matched A/B Bypass:** автоматическое выравнивание громкости при сравнении «до/после» (`Match A/B`).
- **Tonal Balance Overlay:** наложение жанрового референсного коридора АЧХ (`Modern Metal`, `Djent`, `Classic Rock`, `Industrial`) на живой 16-полосный спектр мастер-шины.
- **User Presets (`SAVE` / `LOAD`):** сохранение и загрузка пользовательских XML-пресетов (`.hmm`) в `~/Documents/HeavyMixMaster/Presets/`.
- **Масштабирование интерфейса (`85% / 100% / 120%`)** и сброс любого слайдера по двойному клику.

## Сборка через GitHub Actions
1. Загрузите файлы в корень репозитория GitHub (ветка `main`), включая `.github/workflows/build-au.yml`.
2. Во вкладке **Actions** дождитесь завершения workflow `Build macOS AU Plugin` (включая валидацию `auval`).
3. Скачайте артефакт `HeavyMixMaster-macOS-AU`, распакуйте и перенесите `HeavyMixMaster.component` в `~/Library/Audio/Plug-Ins/Components/`.
4. Выполните в Терминале:
   ```bash
   xattr -cr ~/Library/Audio/Plug-Ins/Components/HeavyMixMaster.component
   killall -9 AudioComponentRegistrar
   ```
5. Перезапустите Logic Pro. Подробная инструкция по работе — в `USER_MANUAL.md`.
