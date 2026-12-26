# 82 параметров HeavyMixMaster 2.0.0

[Главная](../README.md) · [Применение по ролям](../USER_MANUAL.md)

Для `sensitivityDb` в ручном режиме допустимы ±12 дБ. Автокалибровка предлагает ±6 дБ, включая отрицательные значения. Отсутствие рекомендации Focus не меняет параметр. Обновление 1.6.1 сохраняет порядок и ID всех 66 параметров.

Порядок регистрации в [процессоре](../Source/PluginProcessor.cpp). Ручки 42–52 определены в [Production.h](../Source/Production.h). Указаны исходные значения до загрузки сессии, жанра или пресета. Для списков индекс начинается с нуля. Интерфейс показывает подмножество параметров по роли. Измерители, снимки, команды бейджей и настройки интерфейса в эту таблицу не входят.

| № | ID | Имя в хосте | Диапазон или варианты | По умолчанию |
|---|---|---|---|---|
| 1 | `role` | Track Role | Master Hub / Full Drums / Kick / Snare / Toms / Overheads / Bass / Riff Guitar 1 / Riff Guitar 2 / Solo Guitar / Vocals / Synth / FX / Cymbals / Room | Master Hub |
| 2 | `mixGroup` | Mix Group | Group A / Group B / Group C / Group D | Group A |
| 3 | `preset` | Genre Preset | Modern Metal / Djent / Classic Rock / Industrial | Modern Metal |
| 4 | `oversampling` | Master Oversampling | 1x / 2x / 4x | 2x |
| 5 | `conflictClear` | Conflict Clear | 0.0 … 1.0 | 0.65 |
| 6 | `sensitivityDb` | Input Sensitivity (dB) | -12.0 … 12.0 | 0.0 |
| 7 | `palmMuteTight` | Palm-Mute Tight | 0.0 … 1.0 | 0.55 |
| 8 | `drumsFocus` | Drums Focus | 0.0 … 1.0 | 0.72 |
| 9 | `bassFocus` | Bass Focus | 0.0 … 1.0 | 0.55 |
| 10 | `riff1Focus` | Riff Guitar 1 Focus | 0.0 … 1.0 | 0.60 |
| 11 | `riff2Focus` | Riff Guitar 2 Focus | 0.0 … 1.0 | 0.60 |
| 12 | `soloFocus` | Solo Guitar Focus | 0.0 … 1.0 | 0.78 |
| 13 | `vocalsFocus` | Vocals Focus | 0.0 … 1.0 | 0.72 |
| 14 | `synthFocus` | Synth / FX Focus | 0.0 … 1.0 | 0.45 |
| 15 | `monoBassHz` | Mono Bass (Hz) | 20.0 … 180.0 | 115.0 |
| 16 | `masterPunch` | Master Punch | 0.0 … 1.0 | 0.40 |
| 17 | `limiterDrive` | Limiter Drive (dB) | 0.0 … 12.0 | 0.0 |
| 18 | `masterCeiling` | True Peak Ceiling (dB) | -3.0 … -0.1 | -0.3 |
| 19 | `msDucking` | Mid/Side Guitars | Выкл / Вкл | Вкл |
| 20 | `autoCleanup` | Auto HPF/LPF | Выкл / Вкл | Вкл |
| 21 | `autoRmsNorm` | Auto-RMS Calibration | Выкл / Вкл | Вкл |
| 22 | `autoLevel` | Auto-Level Trim (+/-3dB) | Выкл / Вкл | Выкл |
| 23 | `limiterOn` | True-Peak Limiter | Выкл / Вкл | Вкл |
| 24 | `matchBypass` | Loudness-Matched A/B | Выкл / Вкл | Вкл |
| 25 | `globalBypass` | A/B Bypass | Выкл / Вкл | Выкл |
| 26 | `localBypass` | Local Bypass | Выкл / Вкл | Выкл |
| 27 | `deltaSolo` | Delta Solo Conflict | Выкл / Вкл | Выкл |
| 28 | `duckTrim` | Local Duck Trim | 0.0 … 1.5 | 1.0 |
| 29 | `localPmTrim` | Local Palm-Mute Trim | 0.0 … 1.5 | 1.0 |
| 30 | `drumPunch` | Drum Attack Punch | -1.0 … 1.0 | 0.0 |
| 31 | `drumTail` | Drum Tail Control | -1.0 … 1.0 | 0.0 |
| 32 | `outputTrimDb` | Local Output Trim (dB) | -6.0 … 6.0 | 0.0 |
| 33 | `quality` | Processing Mode | Manual / Low Latency / Mixing / Mastering | Mixing |
| 34 | `width` | Stereo Width (%) | 0. … 160. | 100. |
| 35 | `fizz` | Fizz Tamer | 0. … 1. | 0. |
| 36 | `subLock` | Sub Lock | 0. … 1. | 0. |
| 37 | `grit` | Mid Grit | 0. … 1. | 0. |
| 38 | `adaptive` | Adaptive Palm Mute | Выкл / Вкл | Выкл |
| 39 | `separation` | Kick Separation | 0. … 1. | 0. |
| 40 | `legacyGrit` | Legacy Grit | Выкл / Вкл | Выкл |
| 41 | `masterOnly` | Master Only A/B | Выкл / Вкл | Выкл |
| 42 | `smartKick` | Smart Kick | 0 … 1 | 0 |
| 43 | `pocket` | Kick Pocket | 0 … 1 | 0 |
| 44 | `harmonics` | Harmonics | 0 … 1 | 0 |
| 45 | `wall` | Guitar Wall | 0 … 1 | 0 |
| 46 | `lowTune` | Low Tune | 0 … 1 | 0 |
| 47 | `mud` | Mud Control | 0 … 1 | 0 |
| 48 | `crack` | Snare Crack | 0 … 1 | 0 |
| 49 | `cymbal` | Cymbal Soft | 0 … 1 | 0 |
| 50 | `impact` | Drum Impact | 0 … 1 | 0 |
| 51 | `preserve` | Preserve | 0 … 1 | 0 |
| 52 | `tempoRelease` | Tempo Rel. | 0 … 1 | 0 |
| 53 | `resDepth` | Resonance Depth | 0 … 1 | 0 |
| 54 | `resSharp` | Sharpness | 0 … 1 | 0 |
| 55 | `resAttack` | Attack | 0 … 1 | 0 |
| 56 | `resRelease` | Release | 0 … 1 | 0 |
| 57 | `doubleKick` | Double Kick | 0 … 1 | 0 |
| 58 | `tightness` | Guitar Tightness | 0 … 1 | 0 |
| 59 | `translation` | Bass Translation | 0 … 1 | 0 |
| 60 | `snareBody` | Snare Body | 0 … 1 | 0 |
| 61 | `snareRing` | Ring Suppress | 0 … 1 | 0 |
| 62 | `snareSnap` | Snare Snap | 0 … 1 | 0 |
| 63 | `snareSustain` | Sustain | 0 … 1 | 0 |
| 64 | `roomComp` | Room Comp | 0 … 1 | 0 |
| 65 | `roomRumble` | Rumble Cut | 0 … 1 | 0 |
| 66 | `roomSpace` | Room Space | 0 … 1 | 0 |

Параметры 53–66 определены в [Engine.h](../Source/Engine.h). Обе кнопки прослушивания работают только при удержании.




## Studio

- `focusHz` Band Hz · 45 … 8000, по умолчанию 4000
- `focusGain` Band dB · -4 … 4, по умолчанию 0
- `refAmount` Match % · 0 … 100, по умолчанию 0
- `resGuard` Resonance · 0 … 1, по умолчанию 0
- `toneOn` EQ · 0 … 1, по умолчанию 1
- `widthOn` Width · 0 … 1, по умолчанию 1
- `monoOn` Mono Bass · 0 … 1, по умолчанию 1
- `multi` Multiband · 0 … 1, по умолчанию 0
- `glueOn` Glue · 0 … 1, по умолчанию 1
- `satMix` Saturation · 0 … 1, по умолчанию 0
- `clipOn` Clip · 0 … 1, по умолчанию 1
- `character` Character · 0 … 5, по умолчанию 1
- `targetLU` Target LUFS · -24 … -6, по умолчанию -12
- `maxGR` GR budget · 0 … 8, по умолчанию 3
- `safeHits` Protect · 0 … 1, по умолчанию 1
- `channelMute` Channel Mute · 0 … 1, по умолчанию 0
