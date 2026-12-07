# ДЗ3. Уравнение теплопроводности: производительность.
# Цели: all test tsan bench bench-review plots clean
include ../common.mk

# ===== УКАЖИТЕ СВОЙ ВАРИАНТ =====
V     ?= 13
# =================================
# Шаги по времени в замерах масштабирования.
STEPS ?= 50

all: build/heat$(EXE) build/stream$(EXE)

build/heat$(EXE) build/heat_tsan$(EXE): review/external.c

# Корректность: A и B побитово совпадают с seq; seq сходится со вторым порядком
test: build/heat$(EXE)
	@for t in $(TEST_THREADS); do \
	  OMP_NUM_THREADS=$$t ./build/heat$(EXE) $(V) test > build/test.log 2>&1 \
	    || { echo "FAIL: V=$(V), потоков $$t"; cat build/test.log; exit 1; }; \
	  echo "OK   V=$(V), потоков $$t: A, B и ext совпадают с seq, порядок 2"; \
	done

tsan: build/heat_tsan$(EXE)
	@$(call run_tsan,./build/heat_tsan$(EXE) $(V) test)

bench: all
	@mkdir -p results
	# 1. Пропускная способность памяти вашей машины
	$(PYTHON) ../tools/bench.py --cmd "./build/stream$(EXE)" --threads $(THREADS) \
	    --repeat 3 --out results/stream.csv
	# 2. Сильное масштабирование: сетка варианта, A и B против seq
	$(PYTHON) ../tools/bench.py --cmd "./build/heat$(EXE) $(V) {method} strong $(STEPS)" \
	    --threads $(THREADS) --set method=seq,A,B --repeat $(REPEAT) --out results/strong.csv
	# 3. Слабое масштабирование: N = Nw * sqrt(потоков), работа на поток постоянна
	$(PYTHON) ../tools/bench.py --cmd "./build/heat$(EXE) $(V) {method} weak $(STEPS)" \
	    --threads $(THREADS) --set method=A,B --repeat $(REPEAT) --out results/weak.csv
	# 4. Накладные расходы: маленькая сетка, много шагов
	$(PYTHON) ../tools/bench.py --cmd "./build/heat$(EXE) $(V) {method} 128 5000" \
	    --threads $(THREADS) --set method=A,B --repeat $(REPEAT) --out results/small.csv
	# 5. Привязка потоков
	$(PYTHON) ../tools/bench.py --cmd "./build/heat$(EXE) $(V) B strong $(STEPS)" \
	    --threads $(THREADS) --env OMP_PROC_BIND="false;close;spread" --env OMP_PLACES="cores" \
	    --repeat $(REPEAT) --out results/bind.csv

bench-review: all
	$(PYTHON) ../tools/bench.py --cmd "./build/heat$(EXE) $(V) {method} strong $(STEPS)" \
	    --threads $(THREADS) --set method=A,B,ext --repeat $(REPEAT) --out review/benchmark.csv

plots:
	@mkdir -p plots
	$(PYTHON) tools/plot_stream.py
	$(PYTHON) ../tools/plot.py results/strong.csv --kind time --group method -o plots/strong_time.png
	$(PYTHON) ../tools/plot.py results/strong.csv --kind speedup --group method -o plots/strong_speedup.png
	$(PYTHON) ../tools/plot.py results/weak.csv --kind time --group method -o plots/weak_time.png
	$(PYTHON) ../tools/plot.py results/small.csv --kind time --group method -o plots/small_time.png
	$(PYTHON) ../tools/plot.py results/bind.csv --kind time --group OMP_PROC_BIND -o plots/bind_time.png

clean: clean-common

.PHONY: all test tsan bench bench-review plots clean
