# Аудит CIC по плиткам

В [external.c](external.c) сохранена функция `cgppost2l` из PIC Skeleton Codes. [Лицензия](LICENSE) и [оригинальный код](https://github.com/UCLA-Plasma-Simulation-Group/PIC-skeleton-codes/blob/7292f037a73b1bed5ef05d12d5535bab2e286fea/openmp/mpic2/mpush2.c#L700-L813).

В `src/cic.c` стратегия `custom` использует адаптацию этой функции для данных курса. Из `hw2/` её можно проверить через `make test tsan` и измерить отдельно через `make bench-audit`. [Результаты и выводы](../REPORT.md#8-аудит-чужой-версии).
