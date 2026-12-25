# Первая загрузка на GitHub

[Главная](../README.md) · [Сборка](BUILD.md)

В репозиторий нужно поместить **содержимое распакованного архива**. Загруженный целиком ZIP останется одним файлом. Чтобы GitHub отобразил главную страницу и нашёл сборку, README.md, CMakeLists.txt и папка .github должны лежать в корне.

1. Создайте пустой репозиторий HeavyMixMaster без автоматически добавляемых файлов. Выберите видимость, проверьте настройки и лимиты расходов на macOS в GitHub Actions.
2. Распакуйте архив в Finder и откройте папку, где лежит README.md. Нажмите **⌘⇧.** для отображения скрытых файлов.
3. На GitHub нажмите **uploading an existing file** в пустом репозитории или **Add file → Upload files**. В Finder выделите содержимое папки и перетащите в браузер. Не переносите внешнюю папку целиком.
4. Проверьте список. Должны быть видны README.md, CMakeLists.txt, Source, Tests, docs и особенно **.github/workflows/build-au.yml**. Подтвердите **Commit changes** в основную ветку.
5. Если браузер пропустил скрытый каталог, выберите **Add file → Create new file**. Введите полное имя `.github/workflows/build-au.yml`, скопируйте в редактор текст из одноимённого файла архива и сохраните коммит. Не меняйте отступы.
6. Откройте **Actions → Build macOS AU** и [скачайте результат](../README.md). При отключённых Actions проверьте Settings → Actions → General и ограничения организации.

Для поля **About → Description** подойдёт текст ниже. Это поле редактируется отдельно от README.

> HeavyMixMaster — Audio Unit для сведения тяжёлой музыки в Logic Pro. Динамическая расчистка частот, управление гитарами и ударными, калибровка и мастеринг. macOS Universal.

Подходящие темы репозитория — `audio-unit`, `logic-pro`, `juce`, `audio-plugin`, `dsp`, `mixing`, `mastering`, `metal`.

[Загрузка файлов](https://docs.github.com/en/repositories/working-with-files/managing-files/adding-a-file-to-a-repository) · [Скачивание артефактов](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts)

## Обновление существующего репозитория

Перенесите содержимое архива в корень через Add file → Upload files. Проверьте раздел Actions. Если в нём остался старый Build macOS AU Plugin, откройте существующий .github/workflows/build-au.yml через Edit и замените содержимое текстом из docs/build-au.yml.txt. Этот файл дублирует актуальный сценарий для Finder. После установки нового сценария номер пакета определяется автоматически по CMakeLists.txt. Не создавайте второй параллельный workflow.
