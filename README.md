# Process Monitor

Консольный монитор процессов для Linux. Имена сравниваются с `/proc/<pid>/comm`. Для каждого найденного PID показываются загрузка CPU и резидентная память. Вывод обновляется при появлении или завершении процесса, изменении CPU больше чем на 5 процентных пунктов или изменении памяти больше чем на 5 МиБ.

Нужны GCC 10+ и CMake 3.15+.

```sh
cmake -S . -B build
cmake --build build
./build/TaskManager Telegram zoom
```

Для выхода нажмите Ctrl+C.

## Тесты

```sh
cmake --build build --target run_tests
```
