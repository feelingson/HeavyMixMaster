# Сборка HeavyMixMaster 2.0.1

[Главная](../README.md) · [Руководство](../USER_MANUAL.md) · [Результаты испытаний](../RELEASES.md)

## GitHub Actions

[Процесс сборки](../.github/workflows/build-au.yml) запускается при изменении кода в любой ветке, при pull request и вручную. Правки только Markdown и docs не запускают автоматическую сборку. Для ручной сборки выберите Actions → Build macOS AU → Run workflow. Для этого файл workflow должен быть в основной ветке, а у вас должны быть права записи. Для сборки не нужны секреты, Apple ID или сертификат. Проверьте доступность macOS runners и тарификацию GitHub Actions для вашего репозитория перед запуском.

В 2.0.1 обязательны все пять наборов CTest. В дополнение к коду завершения проверяется отчёт JUnit. Пропущенный, отсутствующий или проваленный обязательный тест останавливает упаковку. Тест processor выводит имя параметра, ожидаемое и полученное значения и допуск. У непрерывных параметров после нормализации JUCE допуск равен 0,00001. Для выбора роли, групп и задержки по-прежнему требуется точное совпадение.

При ошибке откройте первый неуспешный шаг. Если сохранились журналы, в Artifacts появится **HeavyMixMaster-diagnostics** со сроком хранения до семи дней. В нём могут быть LastTest.log, ctest.xml и auval.log. При отмене запуска в очереди этих файлов ещё нет.

На macos-15-intel CMake загружает JUCE 8.0.4, собирает обе архитектуры в Release и запускает CTest. После локальной подписи ad hoc утилита ditto создаёт ZIP. Из него плагин устанавливается во временное окружение runner. Проверяются исполняемый файл, обе архитектуры и подпись. Затем auval проверяет AU в родной архитектуре машины. В сводке успешного запуска есть SHA-256, а в Artifacts лежат архив AU и отдельные снимки интерфейса HeavyMixMaster-Interface. Релиз в GitHub Releases автоматически не публикуется.

| Этап | Что проверить при ошибке |
|---|---|
| Configure | Доступность JUCE на GitHub, версию Xcode и первую ошибку CMake |
| Build | Первое сообщение error в журнале компилятора или линкера |
| Test | Имя теста и строку CHECK. dsp проверяет базовые алгоритмы, metal — обработку ролей и шину, safety — лимитер и сброс, engine — модули спутников, processor — взаимодействие с JUCE и состояние |
| Verify | Наличие AU, подпись, код регистрации и раздел FAIL в выводе auval |
| Downloadable AU | Права Actions, доступное хранилище и срок хранения артефактов |

Используйте Re-run failed jobs для временного сбоя. Если ошибка повторяется, приложите номер коммита, этап и фрагмент лога без личных данных. При обновлении версии синхронизируйте CMakeLists.txt, заголовок редактора и документацию. Workflow читает номер из CMakeLists.txt.

## Сборка на Mac

Понадобятся Xcode с macOS SDK, Git и CMake 3.22 или новее. По умолчанию CMake загружает JUCE и собирает Universal Binary. Для локальной копии JUCE укажите при конфигурации `-DFETCHCONTENT_SOURCE_DIR_JUCE=/путь/к/JUCE`.

```sh
cmake -S . -B build -DHMM_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target HeavyMixMaster_AU HmmDspTests HmmMetalTests HmmSafetyTests HmmEngineTests HmmProcessorTests -j4
ctest --test-dir build -C Release --output-on-failure --no-tests=error --timeout 180
```

Компонент находится в `build/HeavyMixMaster_artefacts/Release/AU/`. Локальная сборка не заменяет установленный плагин. После установки проверка выполняется командой `auval -v aufx HvMx HvAu`. Workflow в .github собирает обе архитектуры, запускает тесты, подписывает компонент ad hoc и проверяет его через auval на машине CI. Для публичного распространения потребуется отдельно настроить подпись и нотарификацию.

## Отдельная проверка DSP

JUCE для неё не требуется.

```sh
c++ -std=c++17 -O2 -ISource Tests/Dsp.cpp -o /tmp/hmm-dsp-test
/tmp/hmm-dsp-test
c++ -std=c++17 -O2 -pthread -ISource Tests/Metal.cpp -o /tmp/hmm-metal-test
/tmp/hmm-metal-test
```

[План разработки и проверки AU](../ROADMAP.md)

Тест safety проверяет лимитеры, сброс, границы автоматизации и отдельную оценку пика с интерполяцией 16×. Команда для отдельного запуска — `c++ -std=c++17 -O2 -ISource Tests/Safety.cpp -o /tmp/hmm-safety && /tmp/hmm-safety`.

Тест engine проверяет нейтральность, обработку в стерео, разностные сигналы, детектор серии, новую роль и чтение снимков двух поколений. Для отдельного запуска используйте `c++ -std=c++17 -O2 -ISource Tests/Engine.cpp -o /tmp/hmm-engine && /tmp/hmm-engine`.
