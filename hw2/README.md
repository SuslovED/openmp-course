# ДЗ2. Гонки данных и накопление на сетке

Вариант 13, периодическая сетка 512 × 512, восемь кластеров частиц. [Отчёт](REPORT.md) содержит прогноз, замеры, разбор фрагментов и аудит версии UCLA.

```sh
cd hw2
make all test
make tsan
make hunt-tsan
make bench plots
```

Для графиков нужен Matplotlib. При отдельной Python-среде передайте `PYTHON=../.venv/bin/python`. Для локального Archer передайте `ARCHER_LIB=/путь/к/libarcher.dylib`.

`make bench` сохраняет время стратегий, зависимость от ширины распределения, время фаз `private` и замеры UCLA. `make hunt-tsan` сохраняет предупреждения и численные проверки фрагментов в `results/`.

На этом Mac Archer собран из исходника LLVM 21.1.8. После скачивания `ompt-tsan.cpp` из [указанной версии LLVM](SOURCES.md#источники) его можно собрать и подключить так.

```sh
clang++ -std=c++17 -O2 -dynamiclib -I"$(brew --prefix libomp)/include" \
  ompt-tsan.cpp -o /tmp/openmp-libarcher.dylib
make tsan ARCHER_LIB=/tmp/openmp-libarcher.dylib
make hunt-tsan ARCHER_LIB=/tmp/openmp-libarcher.dylib
```
